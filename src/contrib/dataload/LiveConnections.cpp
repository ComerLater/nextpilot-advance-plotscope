#include "LiveConnections.h"

#include "DataService.h"
#include "DatasetRegistry.h"
#include "ParserService.h"

#include <QHash>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUdpSocket>

#include <chrono>

#ifdef Q_OS_UNIX
#include <QSocketNotifier>
#include <fcntl.h>
#include <termios.h>
#include <unistd.h>
#endif

namespace nextpilot::plotscope::dataset {

using nextpilot::plotscope::data::DataService;
using nextpilot::plotscope::parser::ParserEntry;
using nextpilot::plotscope::parser::ParserService;

// ---------------------------------------------------------------------------
// LiveConnections
// ---------------------------------------------------------------------------
struct LiveConnections::Connection
{
    QUdpSocket *socket = nullptr;
    QTcpSocket *tcpSocket = nullptr;
    QTcpServer *tcpServer = nullptr;
#ifdef Q_OS_UNIX
    int fd = -1;
    QSocketNotifier *notifier = nullptr;
#endif
    LiveConnectionInfo info;
    QHostAddress host;
    quint16 port = 0;
};

namespace {

// 读协议模板文件 → parser options JSON（对位老 connectTcp/connectSerial 的模板处理）。
QByteArray readTemplateOptions(const QString &templatePath)
{
    if (templatePath.isEmpty())
        return QByteArray();
    QFile f(templatePath);
    if (!f.open(QIODevice::ReadOnly))
        return QByteArray();
    return QJsonDocument(QJsonObject{{QStringLiteral("template"), QString::fromUtf8(f.readAll())}})
        .toJson(QJsonDocument::Compact);
}

// 收字节的统一出口：录制旁路（原始字节）→ pipeline 扇出 → 统计。TCP/串口共用。
void dispatchBytes(LiveConnectionInfo &info, data::DataService *service, context::IngestPipeline &pipeline,
                   const QByteArray &buf)
{
    if (buf.isEmpty())
        return;
    if (service)
    {
        const auto nowNs = static_cast<quint64>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::system_clock::now().time_since_epoch())
                .count());
        service->record().writeForSource(info.sourceId, buf, nowNs);
    }
    pipeline.feed(info.sourceId, reinterpret_cast<const uint8_t *>(buf.constData()), buf.size());
    info.packets += 1;
    info.bytes += buf.size();
}

} // namespace

LiveConnections::LiveConnections(DataService *service, QObject *parent) : QObject(parent), m_service(service) {}

LiveConnections::~LiveConnections()
{
    // 逐个断开：释放 socket 并解绑解析器/移除源，避免残留运行态源。
    const auto keys = m_connections.keys();
    for (int sid : keys)
        disconnect(sid);
}

int LiveConnections::connectUdp(const QString &host, quint16 port, const QStringList &parserIds,
                                const QString &formatHint, QString *err)
{
    if (!m_service)
    {
        if (err)
            *err = QStringLiteral("数据服务未初始化");
        return -1;
    }
    QHostAddress addr(host);
    if (addr.isNull() && host != QStringLiteral("localhost"))
    {
        if (err)
            *err = QStringLiteral("无效地址: %1").arg(host);
        return -1;
    }
    if (host == QStringLiteral("localhost"))
        addr = QHostAddress::LocalHost;

    // 定解析器：显式 ids > formatHint 后缀 > csv 默认（UDP 最常见是遥测 CSV 行）。
    QStringList ids = parserIds;
    if (ids.isEmpty() && !formatHint.isEmpty())
    {
        const QString suffix = formatHint.startsWith(QLatin1Char('.')) ? formatHint : QLatin1Char('.') + formatHint;
        if (const ParserEntry *e = ParserService::findByExtension(suffix.toLower()))
            ids << e->info.id;
    }
    if (ids.isEmpty())
    {
        if (const ParserEntry *e = ParserService::findByExtension(QStringLiteral(".csv")))
            ids << e->info.id;
    }
    if (ids.isEmpty())
    {
        if (err)
            *err = QStringLiteral("没有可用的解析器");
        return -1;
    }

    auto &sources = m_service->sources();
    auto &pipeline = m_service->pipeline();

    // 建源：kind=Stream，state=Opening（收到第一个数据报转 Streaming）。
    DataSourceInfo info;
    info.name = QStringLiteral("UDP %1:%2").arg(host).arg(port);
    info.origin = QStringLiteral("udp://%1:%2").arg(host).arg(port);
    info.kind = SourceKind::Stream;
    info.state = SourceState::Opening;
    info.replayable = false;
    for (const QString &pid : ids)
    {
        ParserBinding b;
        b.parserId = pid;
        b.topic = QString();
        b.active = true;
        info.parsers << b;
    }
    const int sourceId = sources.add(info);
    if (sourceId < 0)
    {
        if (err)
            *err = QStringLiteral("数据源登记失败");
        return -1;
    }

    // 绑定解析器（每个 (源,解析器) 一个独立实例 + 独立数据集）。
    QVector<int> datasetIds;
    for (const QString &pid : ids)
    {
        ParserBinding b;
        b.parserId = pid;
        b.active = true;
        const auto bound = pipeline.bindParser(sourceId, b);
        if (!bound)
        {
            sources.remove(sourceId);
            if (err)
                *err = bound.error().message;
            return -1;
        }
        sources.addDataset(sourceId, bound.value());
        datasetIds << bound.value();
    }

    // 建 socket：绑定端口接收。
    auto *link = new Connection();
    link->host = addr;
    link->port = port;
    link->info.sourceId = sourceId;
    link->info.name = info.name;
    link->info.endpoint = info.origin;
    link->info.parsers = ids;

    auto *socket = new QUdpSocket(this);
    if (!socket->bind(addr, port))
    {
        sources.remove(sourceId);
        socket->deleteLater();
        if (err)
            *err = socket->errorString();
        return -1;
    }
    link->socket = socket;

    // readyRead：读一个数据报 → 先送 sink 录制旁路 → 再喂该源所有解析器（扇出）。
    // 顺序铁律：录制拿的是**原始字节**（保真、可回放），必须在解析前抄送；
    // 录制失败不阻断解析——sink 是旁路，不是主链路的闸门。
    QObject::connect(socket, &QUdpSocket::readyRead, this, [this, link, &sources, &pipeline]() {
        if (link->info.paused)
            return;
        while (link->socket->hasPendingDatagrams())
        {
            const qint64 size = link->socket->pendingDatagramSize();
            if (size <= 0)
                break;
            QByteArray buf;
            buf.resize(static_cast<int>(size));
            const qint64 n = link->socket->readDatagram(buf.data(), buf.size());
            if (n <= 0)
                break;
            // sink 旁路：把本源原始字节扇出到匹配的录制路（sourceId==-1 或 ==本源）。
            if (m_service)
            {
                const auto nowNs = static_cast<quint64>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                                                            std::chrono::system_clock::now().time_since_epoch())
                                                            .count());
                m_service->record().writeForSource(link->info.sourceId, buf, nowNs);
            }
            pipeline.feed(link->info.sourceId, reinterpret_cast<const uint8_t *>(buf.constData()), n);
            link->info.packets += 1;
            link->info.bytes += n;
        }
        // 首个数据报后由 Opening 转 Streaming。
        if (link->info.packets > 0)
            sources.setState(link->info.sourceId, SourceState::Streaming);
    });

    m_connections.insert(sourceId, link);
    return sourceId;
}

int LiveConnections::connectTcp(const QString &host, quint16 port, const QStringList &parserIds,
                                const QString &templatePath, QString *err, QString *modeOut)
{
    if (!m_service)
    {
        if (err)
            *err = QStringLiteral("数据服务未初始化");
        return -1;
    }
    if (port == 0)
    {
        if (err)
            *err = QStringLiteral("TCP 端口无效");
        return -1;
    }
    QStringList ids = parserIds;
    if (ids.isEmpty())
    {
        if (err)
            *err = QStringLiteral("请指定解析器");
        return -1;
    }
    const QByteArray parserOptions = readTemplateOptions(templatePath);
    if (!templatePath.isEmpty() && parserOptions.isEmpty())
    {
        if (err)
            *err = QStringLiteral("无法读取模板: %1").arg(templatePath);
        return -1;
    }

    auto &sources = m_service->sources();
    auto &pipeline = m_service->pipeline();
    const bool listen = host.isEmpty() || host == QLatin1String("0.0.0.0");
    const QString url = QStringLiteral("tcp://%1:%2").arg(host).arg(port);

    DataSourceInfo info;
    info.name = QStringLiteral("TCP %1:%2").arg(host).arg(port);
    info.origin = url;
    info.kind = SourceKind::Stream;
    info.state = SourceState::Opening;
    info.replayable = false;
    for (const QString &pid : ids)
    {
        ParserBinding b;
        b.parserId = pid;
        b.active = true;
        b.options = parserOptions;
        info.parsers << b;
    }
    const int sourceId = sources.add(info);
    if (sourceId < 0)
    {
        if (err)
            *err = QStringLiteral("数据源登记失败");
        return -1;
    }
    for (const QString &pid : ids)
    {
        ParserBinding b;
        b.parserId = pid;
        b.active = true;
        b.options = parserOptions;
        const auto bound = pipeline.bindParser(sourceId, b);
        if (!bound)
        {
            sources.remove(sourceId);
            if (err)
                *err = bound.error().message;
            return -1;
        }
        sources.addDataset(sourceId, bound.value());
    }

    auto *link = new Connection();
    link->info.sourceId = sourceId;
    link->info.name = info.name;
    link->info.endpoint = url;
    link->info.parsers = ids;
    link->port = port;

    if (listen)
    {
        auto *server = new QTcpServer(this);
        if (!server->listen(QHostAddress::Any, port))
        {
            if (err)
                *err = server->errorString();
            delete server;
            sources.remove(sourceId);
            delete link;
            return -1;
        }
        link->tcpServer = server;
        QObject::connect(server, &QTcpServer::newConnection, this, [this, link, server, &sources, &pipeline]() {
            while (server->hasPendingConnections())
            {
                QTcpSocket *conn = server->nextPendingConnection();
                QObject::connect(conn, &QTcpSocket::readyRead, conn, [this, link, conn, &sources, &pipeline]() {
                    if (link->info.paused)
                        return;
                    dispatchBytes(link->info, m_service, pipeline, conn->readAll());
                    if (link->info.packets > 0)
                        sources.setState(link->info.sourceId, SourceState::Streaming);
                });
            }
        });
    }
    else
    {
        auto *sock = new QTcpSocket(this);
        QObject::connect(sock, &QTcpSocket::readyRead, sock, [this, link, sock, &sources, &pipeline]() {
            if (link->info.paused)
                return;
            dispatchBytes(link->info, m_service, pipeline, sock->readAll());
            if (link->info.packets > 0)
                sources.setState(link->info.sourceId, SourceState::Streaming);
        });
        sock->connectToHost(host, port);
        link->tcpSocket = sock;
    }
    if (modeOut)
        *modeOut = listen ? QStringLiteral("listen") : QStringLiteral("client");
    m_connections.insert(sourceId, link);
    return sourceId;
}

int LiveConnections::connectSerial(const QString &device, int baud, const QStringList &parserIds,
                                   const QString &templatePath, QString *err)
{
#ifndef Q_OS_UNIX
    if (err)
        *err = QStringLiteral("串口前端目前只在 Linux/Unix 上实现");
    return -1;
#else
    if (!m_service)
    {
        if (err)
            *err = QStringLiteral("数据服务未初始化");
        return -1;
    }
    static const QHash<int, int> kBaud = [] {
        QHash<int, int> m{{9600, B9600},   {19200, B19200},   {38400, B38400},
                          {57600, B57600}, {115200, B115200}, {230400, B230400}};
#ifdef B460800
        m.insert(460800, B460800);
#endif
#ifdef B921600
        m.insert(921600, B921600);
#endif
        return m;
    }();
    if (!kBaud.contains(baud))
    {
        if (err)
            *err = QStringLiteral("不支持的波特率: %1").arg(baud);
        return -1;
    }
    QStringList ids = parserIds;
    if (ids.isEmpty())
    {
        if (err)
            *err = QStringLiteral("请指定解析器");
        return -1;
    }
    const QByteArray parserOptions = readTemplateOptions(templatePath);
    if (!templatePath.isEmpty() && parserOptions.isEmpty())
    {
        if (err)
            *err = QStringLiteral("无法读取模板: %1").arg(templatePath);
        return -1;
    }

    // 先开设备再登记源：打不开就不在树里留假源。
    const int fd = ::open(device.toUtf8().constData(), O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (fd < 0)
    {
        if (err)
            *err = QStringLiteral("打开串口失败: %1").arg(device);
        return -1;
    }
    struct termios tio{};
    if (::tcgetattr(fd, &tio) == 0)
    {
        ::cfmakeraw(&tio);
        ::cfsetispeed(&tio, static_cast<speed_t>(kBaud.value(baud)));
        ::cfsetospeed(&tio, static_cast<speed_t>(kBaud.value(baud)));
        tio.c_cflag |= (CLOCAL | CREAD);
        tio.c_cc[VMIN] = 0;
        tio.c_cc[VTIME] = 0;
        ::tcsetattr(fd, TCSANOW, &tio);
    }

    auto &sources = m_service->sources();
    auto &pipeline = m_service->pipeline();
    const QString url = QStringLiteral("serial://%1:%2").arg(device).arg(baud);
    DataSourceInfo info;
    info.name = device;
    info.origin = url;
    info.kind = SourceKind::Stream;
    info.state = SourceState::Opening;
    info.replayable = false;
    for (const QString &pid : ids)
    {
        ParserBinding b;
        b.parserId = pid;
        b.active = true;
        b.options = parserOptions;
        info.parsers << b;
    }
    const int sourceId = sources.add(info);
    if (sourceId < 0)
    {
        ::close(fd);
        if (err)
            *err = QStringLiteral("数据源登记失败");
        return -1;
    }
    for (const QString &pid : ids)
    {
        ParserBinding b;
        b.parserId = pid;
        b.active = true;
        b.options = parserOptions;
        const auto bound = pipeline.bindParser(sourceId, b);
        if (!bound)
        {
            ::close(fd);
            sources.remove(sourceId);
            if (err)
                *err = bound.error().message;
            return -1;
        }
        sources.addDataset(sourceId, bound.value());
    }

    auto *link = new Connection();
    link->info.sourceId = sourceId;
    link->info.name = info.name;
    link->info.endpoint = url;
    link->info.parsers = ids;
    link->fd = fd;
    auto *notifier = new QSocketNotifier(fd, QSocketNotifier::Read, this);
    link->notifier = notifier;
    QObject::connect(notifier, &QSocketNotifier::activated, this, [this, link, fd, &sources, &pipeline]() {
        if (link->info.paused)
            return;
        char buf[8192];
        while (true)
        {
            const ssize_t n = ::read(fd, buf, sizeof buf);
            if (n <= 0)
                break;
            dispatchBytes(link->info, m_service, pipeline, QByteArray(buf, static_cast<int>(n)));
        }
        if (link->info.packets > 0)
            sources.setState(link->info.sourceId, SourceState::Streaming);
    });
    m_connections.insert(sourceId, link);
    return sourceId;
#endif
}

bool LiveConnections::pause(int sourceId, bool paused)
{
    auto it = m_connections.find(sourceId);
    if (it == m_connections.end())
        return false;
    (*it)->info.paused = paused;
    if (m_service)
        m_service->sources().setState(sourceId, paused ? SourceState::Paused : SourceState::Streaming);
    return true;
}

bool LiveConnections::disconnect(int sourceId)
{
    auto it = m_connections.find(sourceId);
    if (it == m_connections.end())
        return false;
    // 先取走所有权再逐项释放：Connection 是普通 struct（非 QObject、无 parent），
    // 不 delete 就是每次连接泄漏一个（socket 有 parent 能回收，Connection 本身不会）。
    Connection *conn = *it;
    m_connections.erase(it);
    if (conn->socket)
        conn->socket->deleteLater();
    if (conn->tcpSocket)
        conn->tcpSocket->deleteLater();
    if (conn->tcpServer)
        conn->tcpServer->deleteLater();
#ifdef Q_OS_UNIX
    // 竞态防御：先停 notifier 再关 fd——deleteLater 是延迟删除，事件循环处理删除前
    // notifier 仍可能携带已关闭的 fd 被激活。
    if (conn->notifier)
        conn->notifier->setEnabled(false);
    if (conn->fd >= 0)
        ::close(conn->fd);
    if (conn->notifier)
        conn->notifier->deleteLater();
#endif
    if (m_service)
    {
        auto &pipeline = m_service->pipeline();
        for (const QString &pid : conn->info.parsers)
            pipeline.unbindParser(sourceId, pid);
        m_service->sources().remove(sourceId);
    }
    delete conn;
    return true;
}

QVariantList LiveConnections::stats() const
{
    QVariantList out;
    for (auto it = m_connections.constBegin(); it != m_connections.constEnd(); ++it)
    {
        const LiveConnectionInfo &s = (*it)->info;
        out.append(QVariantMap{{QStringLiteral("id"), s.sourceId},
                               {QStringLiteral("name"), s.name},
                               {QStringLiteral("origin"), s.endpoint},
                               {QStringLiteral("packets"), s.packets},
                               {QStringLiteral("bytes"), s.bytes},
                               {QStringLiteral("dropped"), s.dropped},
                               {QStringLiteral("paused"), s.paused},
                               {QStringLiteral("parsers"), s.parsers},
                               {QStringLiteral("error"), s.error}});
    }
    return out;
}

const LiveConnectionInfo *LiveConnections::connection(int sourceId) const
{
    auto it = m_connections.constFind(sourceId);
    return it == m_connections.constEnd() ? nullptr : &(*it)->info;
}

} // namespace nextpilot::plotscope::dataset
