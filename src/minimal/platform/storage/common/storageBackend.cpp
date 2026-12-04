#include "platform/storage/common/storageBackend.h"

#include <QJsonArray>
#include <QJsonDocument>

#include <cstdlib>

namespace nextpilot::plotscope::storage {

Storage::Storage(IStorageDatabase *database, const StorageOptions &options, QObject *parent)
    : IStorage(parent), m_database(database), m_options(options)
{
}

Storage::~Storage() = default;

void Storage::init()
{
    // 对位基准 Storage.init（storage.ts:199-216）：hint 为 STORAGE_DOES_NOT_EXIST 时直接返回，
    // 不读库（库刚新建，必然没有条目）；否则整库载入缓存。
    if (m_options.hint == StorageHint::StorageDoesNotExist)
        return;
    if (m_database)
        m_cache = m_database->getItems();
}

QString Storage::encodeValue(const QJsonValue &value)
{
    // 对位基准 Storage.set 的编码分支：非字符串统一 JSON.stringify。
    if (value.isString())
        return value.toString();
    if (value.isBool())
        return value.toBool() ? QStringLiteral("true") : QStringLiteral("false");
    if (value.isDouble())
        return QString::number(value.toDouble(), 'g', 17);
    if (value.isObject())
        return QString::fromUtf8(QJsonDocument(value.toObject()).toJson(QJsonDocument::Compact));
    if (value.isArray())
        return QString::fromUtf8(QJsonDocument(value.toArray()).toJson(QJsonDocument::Compact));
    return QString();
}

QJsonValue Storage::decodeValue(const QString &raw)
{
    // 对位基准 Storage.get 的解析分支：先 JSON.parse，抛错则原样返回。
    QJsonParseError error{};
    const QJsonDocument doc = QJsonDocument::fromJson(raw.toUtf8(), &error);
    if (error.error == QJsonParseError::NoError)
    {
        if (doc.isObject())
            return doc.object();
        if (doc.isArray())
            return doc.array();
    }
    return raw;
}

QJsonObject Storage::items() const
{
    QJsonObject result;
    for (auto it = m_cache.constBegin(); it != m_cache.constEnd(); ++it)
        result.insert(it.key(), decodeValue(it.value()));
    return result;
}

int Storage::size() const { return m_cache.size(); }

QString Storage::get(const QString &key, const QString &fallback) const
{
    // 对位基准 Storage.get（storage.ts:222-227）：直接返回 cache 里的**原始文本**，不做 JSON 解析。
    const auto it = m_cache.constFind(key);
    if (it == m_cache.constEnd())
        return fallback;
    return it.value();
}

bool Storage::getBoolean(const QString &key, bool fallback) const
{
    // 对位基准 Storage.getBoolean（storage.ts:230-238）：`value === 'true'` 才算真，其余一律假；
    // 键不存在才回落到 fallback。注意这意味着"脏值"等同 false，而不是 undefined。
    const auto it = m_cache.constFind(key);
    if (it == m_cache.constEnd())
        return fallback;
    return it.value() == QStringLiteral("true");
}

double Storage::getNumber(const QString &key, double fallback) const
{
    // 对位基准 Storage.getNumber（storage.ts:242-250）：`parseInt(value, 10)`。
    // parseInt 语义：跳过前导空白、解析整数前缀、遇非数字即止、无数字则 NaN → 回落 fallback。
    const auto it = m_cache.constFind(key);
    if (it == m_cache.constEnd())
        return fallback;
    const QByteArray raw = it.value().toUtf8();
    const char *begin = raw.constData();
    char *end = nullptr;
    const long parsed = std::strtol(begin, &end, 10);
    if (end == begin)
        return fallback;
    return static_cast<double>(parsed);
}

QJsonObject Storage::getObject(const QString &key, const QJsonObject &fallback) const
{
    // 对位基准 Storage.getObject（storage.ts:254-262）：`parse(value)`。
    // 基准 parse 在非法 JSON 时抛错；C++ 无对应异常契约，退化为返回 fallback（承载差异，已在文档标注）。
    const auto it = m_cache.constFind(key);
    if (it == m_cache.constEnd())
        return fallback;
    const QJsonValue value = decodeValue(it.value());
    return value.isObject() ? value.toObject() : fallback;
}

void Storage::set(const QString &key, const QJsonValue &value, bool external)
{
    // 对位基准 Storage.set：pendingInserts 记录 + cache 同步，事件照发。
    const QString encoded = encodeValue(value);
    m_pendingDeletes.remove(key);
    m_pendingInserts.insert(key, encoded);
    m_cache.insert(key, encoded);
    emit didChangeStorage(StorageChangeEvent{key, external});
}

void Storage::remove(const QString &key, bool external)
{
    // 对位基准 Storage.delete：pendingDeletes 记录 + cache 移除；未写过的键也要落删除。
    m_pendingInserts.remove(key);
    if (m_cache.remove(key) == 0 && !m_pendingDeletes.contains(key))
    {
        emit didChangeStorage(StorageChangeEvent{key, external});
        return;
    }
    m_pendingDeletes.insert(key);
    emit didChangeStorage(StorageChangeEvent{key, external});
}

void Storage::flush(int delay)
{
    // 对位基准 Storage.flush：把 pending 增量交给 database，成功后清空。
    Q_UNUSED(delay);
    if (!m_database)
        return;
    if (m_pendingInserts.isEmpty() && m_pendingDeletes.isEmpty())
        return;
    StorageUpdateRequest request;
    request.insert = m_pendingInserts;
    request.deleteKeys = m_pendingDeletes;
    m_database->updateItems(request);
    m_pendingInserts.clear();
    m_pendingDeletes.clear();
}

void Storage::optimize()
{
    if (m_database)
        m_database->optimize();
}

void Storage::close()
{
    // 对位基准 Storage.close：先 flush 再关库。
    flush();
    if (m_database)
        m_database->close();
}

} // namespace nextpilot::plotscope::storage
