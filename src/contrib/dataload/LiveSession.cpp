#include "LiveSession.h"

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
// UdpByteSource：IByteSource 的非阻塞拉取视图。
// ---------------------------------------------------------------------------
UdpByteSource::UdpByteSource(QUdpSocket *socket, QString origin) : m_socket(socket), m_origin(std::move(origin)) {}

UdpByteSource::~UdpByteSource() = default;

qint64 UdpByteSource::read(char *buf, qint64 maxBytes)
{
    if (!m_socket || maxBytes <= 0 || !m_socket->hasPendingDatagrams())
        return 0;
    const qint64 n = m_socket->readDatagram(buf, maxBytes);
    if (n > 0)
        m_total += n;
    return n;
}

// ---------------------------------------------------------------------------
// LiveSessionManager
// ---------------------------------------------------------------------------
struct LiveSessionManager::Session
{
    QUdpSocket *socket = nullptr;
    QTcpSocket *tcpSocket = nullptr;
    QTcpServer *tcpServer = nullptr;
#ifdef Q_OS_UNIX
    int fd = -1;
    QSocketNotifier *notifier = nullptr;
#endif
    LiveSessionInfo info;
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
void dispatchBytes(LiveSessionInfo &info, data::DataService *service, context::IngestPipeline &pipeline,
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

LiveSessionManager::LiveSessionManager(DataService *service, QObject *parent) : QObject(parent), m_service(service) {}

LiveSessionManager::~LiveSessionManager()
{
    // 逐个断开：释放 socket 并解绑解析器/移除源，避免残留运行态源。
    const auto keys = m_sessions.keys();
    for (int sid : keys)
        disconnect(sid);
}

int LiveSessionManager::connectUdp(const QString &host, quint16 port, const QStringList &parserIds,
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
    auto *session = new Session();
    session->host = addr;
    session->port = port;
    session->info.sourceId = sourceId;
    session->info.name = info.name;
    session->info.endpoint = info.origin;
    session->info.parsers = ids;

    auto *socket = new QUdpSocket(this);
    if (!socket->bind(addr, port))
    {
        sources.remove(sourceId);
        socket->deleteLater();
        if (err)
            *err = socket->errorString();
        return -1;
    }
    session->socket = socket;

    // readyRead：读一个数据报 → 先送 sink 录制旁路 → 再喂该源所有解析器（扇出）。
    // 顺序铁律：录制拿的是**原始字节**（保真、可回放），必须在解析前抄送；
    // 录制失败不阻断解析——sink 是旁路，不是主链路的闸门。
    QObject::connect(socket, &QUdpSocket::readyRead, this, [this, session, &sources, &pipeline]() {
        if (session->info.paused)
            return;
        while (session->socket->hasPendingDatagrams())
        {
            const qint64 size = session->socket->pendingDatagramSize();
            if (size <= 0)
                break;
            QByteArray buf;
            buf.resize(static_cast<int>(size));
            const qint64 n = session->socket->readDatagram(buf.data(), buf.size());
            if (n <= 0)
                break;
            // sink 旁路：把本源原始字节扇出到匹配的录制路（sourceId==-1 或 ==本源）。
            if (m_service)
            {
                const auto nowNs = static_cast<quint64>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                                                            std::chrono::system_clock::now().time_since_epoch())
                                                            .count());
                m_service->record().writeForSource(session->info.sourceId, buf, nowNs);
            }
            pipeline.feed(session->info.sourceId, reinterpret_cast<const uint8_t *>(buf.constData()), n);
            session->info.packets += 1;
            session->info.bytes += n;
        }
        // 首个数据报后由 Opening 转 Streaming。
        if (session->info.packets > 0)
            sources.setState(session->info.sourceId, SourceState::Streaming);
    });

    m_sessions.insert(sourceId, session);
    return sourceId;
}

int LiveSessionManager::connectTcp(const QString &host, quint16 port, const QStringList &parserIds,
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

    auto *session = new Session();
    session->info.sourceId = sourceId;
    session->info.name = info.name;
    session->info.endpoint = url;
    session->info.parsers = ids;
    session->port = port;

    if (listen)
    {
        auto *server = new QTcpServer(this);
        if (!server->listen(QHostAddress::Any, port))
        {
            if (err)
                *err = server->errorString();
            delete server;
            sources.remove(sourceId);
            delete session;
            return -1;
        }
        session->tcpServer = server;
        QObject::connect(server, &QTcpServer::newConnection, this, [this, session, server, &sources, &pipeline]() {
            while (server->hasPendingConnections())
            {
                QTcpSocket *conn = server->nextPendingConnection();
                QObject::connect(conn, &QTcpSocket::readyRead, conn, [this, session, conn, &sources, &pipeline]() {
                    if (session->info.paused)
                        return;
                    dispatchBytes(session->info, m_service, pipeline, conn->readAll());
                    if (session->info.packets > 0)
                        sources.setState(session->info.sourceId, SourceState::Streaming);
                });
            }
        });
    }
    else
    {
        auto *sock = new QTcpSocket(this);
        QObject::connect(sock, &QTcpSocket::readyRead, sock, [this, session, sock, &sources, &pipeline]() {
            if (session->info.paused)
                return;
            dispatchBytes(session->info, m_service, pipeline, sock->readAll());
            if (session->info.packets > 0)
                sources.setState(session->info.sourceId, SourceState::Streaming);
        });
        sock->connectToHost(host, port);
        session->tcpSocket = sock;
    }
    if (modeOut)
        *modeOut = listen ? QStringLiteral("listen") : QStringLiteral("client");
    m_sessions.insert(sourceId, session);
    return sourceId;
}

int LiveSessionManager::connectSerial(const QString &device, int baud, const QStringList &parserIds,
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

    auto *session = new Session();
    session->info.sourceId = sourceId;
    session->info.name = info.name;
    session->info.endpoint = url;
    session->info.parsers = ids;
    session->fd = fd;
    auto *notifier = new QSocketNotifier(fd, QSocketNotifier::Read, this);
    session->notifier = notifier;
    QObject::connect(notifier, &QSocketNotifier::activated, this, [this, session, fd, &sources, &pipeline]() {
        if (session->info.paused)
            return;
        char buf[8192];
        while (true)
        {
            const ssize_t n = ::read(fd, buf, sizeof buf);
            if (n <= 0)
                break;
            dispatchBytes(session->info, m_service, pipeline, QByteArray(buf, static_cast<int>(n)));
        }
        if (session->info.packets > 0)
            sources.setState(session->info.sourceId, SourceState::Streaming);
    });
    m_sessions.insert(sourceId, session);
    return sourceId;
#endif
}

bool LiveSessionManager::pause(int sourceId, bool paused)
{
    auto it = m_sessions.find(sourceId);
    if (it == m_sessions.end())
        return false;
    (*it)->info.paused = paused;
    if (m_service)
        m_service->sources().setState(sourceId, paused ? SourceState::Paused : SourceState::Streaming);
    return true;
}

bool LiveSessionManager::disconnect(int sourceId)
{
    auto it = m_sessions.find(sourceId);
    if (it == m_sessions.end())
        return false;
    if ((*it)->socket)
        (*it)->socket->deleteLater();
    if ((*it)->tcpSocket)
        (*it)->tcpSocket->deleteLater();
    if ((*it)->tcpServer)
        (*it)->tcpServer->deleteLater();
#ifdef Q_OS_UNIX
    if ((*it)->notifier)
        (*it)->notifier->deleteLater();
    if ((*it)->fd >= 0)
        ::close((*it)->fd);
#endif
    if (m_service)
    {
        auto &pipeline = m_service->pipeline();
        for (const QString &pid : (*it)->info.parsers)
            pipeline.unbindParser(sourceId, pid);
        m_service->sources().remove(sourceId);
    }
    m_sessions.erase(it);
    return true;
}

QVariantList LiveSessionManager::stats() const
{
    QVariantList out;
    for (auto it = m_sessions.constBegin(); it != m_sessions.constEnd(); ++it)
    {
        const LiveSessionInfo &s = (*it)->info;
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

const LiveSessionInfo *LiveSessionManager::session(int sourceId) const
{
    auto it = m_sessions.constFind(sourceId);
    return it == m_sessions.constEnd() ? nullptr : &(*it)->info;
}

} // namespace nextpilot::plotscope::dataset
