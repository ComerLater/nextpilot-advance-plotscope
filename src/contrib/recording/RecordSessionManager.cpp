#include "RecordSessionManager.h"

#include "McapCodec.h"
#include "RawCodec.h"
#include "RecordingBackend.h"
#include "RecordingFormat.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QVariantMap>

#include <algorithm>

namespace nextpilot::plotscope::rec {

struct RecordSessionManager::Session
{
    RecordSessionInfo info;
    std::shared_ptr<Recorder> recorder;
};

RecordSessionManager::RecordSessionManager()
{
    // 进程启动期登记内置机制选项（raw/mcap × file/udp）。
    // 幂等：Hub 内部对重复 id 先到者为准。
    RecordingFormatRegistry::installBuiltinFormats();
    RecordingBackendRegistry::installBuiltinBackends();
}

RecordSessionManager::~RecordSessionManager() { stopAll(); }

int RecordSessionManager::start(const QString &formatId, const QString &backendId, const QString &endpoint,
                                const QString &topic, QString *err, int sourceId)
{
    if (endpoint.isEmpty())
    {
        if (err)
            *err = QStringLiteral("录制端点不能为空");
        return -1;
    }

    // header/schema 记录来源元信息：格式自包含（mcap 回放无需外部模板）。
    QJsonObject meta;
    meta.insert(QStringLiteral("format"), formatId);
    meta.insert(QStringLiteral("backend"), backendId);
    meta.insert(QStringLiteral("endpoint"), endpoint);
    const QByteArray headerJson = QJsonDocument(meta).toJson(QJsonDocument::Compact);

    QString createErr;
    auto rec = Recorder::create(formatId, backendId, endpoint, headerJson, &createErr);
    if (!rec.ok())
    {
        if (err)
            *err = createErr.isEmpty() ? rec.error().message : createErr;
        return -1;
    }

    const int id = m_nextId++;
    auto *session = new Session();
    session->info.id = id;
    session->info.sourceId = sourceId;
    session->info.formatId = formatId;
    session->info.backendId = backendId;
    session->info.endpoint = endpoint;
    session->info.topic = topic.isEmpty() ? QStringLiteral("/data") : topic;
    session->info.open = true;
    session->recorder = rec.value();
    m_sessions.insert(id, session);
    return id;
}

int RecordSessionManager::writeForSource(int sourceId, const QByteArray &payload, quint64 timeNs, QString *err)
{
    int written = 0;
    for (Session *session : m_sessions)
    {
        if (!session || !session->recorder || !session->info.open)
            continue;
        // -1 = 录制所有源；>=0 只录绑定源。
        if (session->info.sourceId >= 0 && session->info.sourceId != sourceId)
            continue;
        QString oneErr;
        if (session->recorder->writeMessage(session->info.topic, payload, timeNs, &oneErr))
        {
            session->info.bytes = session->recorder->bytesWritten();
            ++written;
        }
        else if (err && oneErr.isEmpty() == false && written == 0)
        {
            *err = oneErr; // 只回报第一条失败，避免覆盖已成功路的进度
        }
    }
    return written;
}

bool RecordSessionManager::writeMessage(int id, const QByteArray &payload, quint64 timeNs, QString *err)
{
    Session *session = m_sessions.value(id, nullptr);
    if (!session || !session->recorder)
    {
        if (err)
            *err = QStringLiteral("录制路不存在: %1").arg(id);
        return false;
    }
    if (!session->recorder->writeMessage(session->info.topic, payload, timeNs, err))
        return false;
    session->info.bytes = session->recorder->bytesWritten();
    return true;
}

bool RecordSessionManager::writeBytes(int id, const QByteArray &data, QString *err)
{
    Session *session = m_sessions.value(id, nullptr);
    if (!session || !session->recorder)
    {
        if (err)
            *err = QStringLiteral("录制路不存在: %1").arg(id);
        return false;
    }
    if (!session->recorder->writeBytes(data, err))
        return false;
    session->info.bytes = session->recorder->bytesWritten();
    return true;
}

bool RecordSessionManager::stop(int id, QString *err)
{
    Session *session = m_sessions.take(id);
    if (!session)
    {
        if (err)
            *err = QStringLiteral("录制路不存在: %1").arg(id);
        return false;
    }
    const bool ok = session->recorder ? session->recorder->close(err) : true;
    delete session;
    return ok;
}

void RecordSessionManager::stopAll()
{
    for (Session *session : m_sessions)
    {
        if (session->recorder)
            session->recorder->close(nullptr);
        delete session;
    }
    m_sessions.clear();
}

QVariantList RecordSessionManager::list() const
{
    QVariantList rows;
    // 按 id 升序遍历，保证状态显示稳定。
    QList<int> ids = m_sessions.keys();
    std::sort(ids.begin(), ids.end());
    for (int id : ids)
    {
        const Session *session = m_sessions.value(id, nullptr);
        if (!session)
            continue;
        QVariantMap row;
        row.insert(QStringLiteral("id"), session->info.id);
        row.insert(QStringLiteral("sourceId"), session->info.sourceId);
        row.insert(QStringLiteral("format"), session->info.formatId);
        row.insert(QStringLiteral("backend"), session->info.backendId);
        row.insert(QStringLiteral("endpoint"), session->info.endpoint);
        row.insert(QStringLiteral("topic"), session->info.topic);
        row.insert(QStringLiteral("bytes"), session->info.bytes);
        row.insert(QStringLiteral("open"), session->info.open);
        rows.append(row);
    }
    return rows;
}

const RecordSessionInfo *RecordSessionManager::session(int id) const
{
    const Session *session = m_sessions.value(id, nullptr);
    return session ? &session->info : nullptr;
}

} // namespace nextpilot::plotscope::rec
