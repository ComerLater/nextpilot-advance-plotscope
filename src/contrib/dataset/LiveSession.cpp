#include "LiveSession.h"

#include "DataService.h"
#include "DatasetRegistry.h"
#include "ParserService.h"

#include <QUdpSocket>

#include <chrono>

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
    LiveSessionInfo info;
    QHostAddress host;
    quint16 port = 0;
};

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
