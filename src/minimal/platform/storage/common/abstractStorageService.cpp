#include "platform/storage/common/abstractStorageService.h"

#include <QJsonDocument>

namespace nextpilot::plotscope::storage {

namespace {
// 对位基准 TARGET_KEY（storage.ts:11）。
const QString TARGET_KEY = QStringLiteral("__$__targetStorageMarker");
} // namespace

AbstractStorageService::AbstractStorageService(QObject *parent) : QObject(parent) {}

QString AbstractStorageService::get(const QString &key, StorageScope scope, const QString &fallback) const
{
    // 对位基准 get()：转发 getStorage(scope)?.get(key, fallbackValue)。
    IStorage *storage = getStorage(scope);
    return storage ? storage->get(key, fallback) : fallback;
}

bool AbstractStorageService::getBoolean(const QString &key, StorageScope scope, bool fallback) const
{
    IStorage *storage = getStorage(scope);
    return storage ? storage->getBoolean(key, fallback) : fallback;
}

double AbstractStorageService::getNumber(const QString &key, StorageScope scope, double fallback) const
{
    IStorage *storage = getStorage(scope);
    return storage ? storage->getNumber(key, fallback) : fallback;
}

QJsonObject AbstractStorageService::getObject(const QString &key, StorageScope scope, const QJsonObject &fallback) const
{
    IStorage *storage = getStorage(scope);
    return storage ? storage->getObject(key, fallback) : fallback;
}

void AbstractStorageService::store(const QString &key, const QJsonValue &value, StorageScope scope)
{
    // 对位基准 store()：null/undefined 走 remove；暂停事件后更新 target 映射与后端值。
    if (value.isNull() || value.isUndefined())
    {
        remove(key, scope);
        return;
    }
    withPausedEmitters([&]() {
        updateKeyTarget(key, scope, StorageTarget::USER, false);
        if (IStorage *storage = getStorage(scope))
            storage->set(key, value, false);
    });
}

void AbstractStorageService::remove(const QString &key, StorageScope scope)
{
    withPausedEmitters([&]() {
        updateKeyTarget(key, scope, StorageTarget::USER, false); // 基准传 undefined 清映射
        if (IStorage *storage = getStorage(scope))
            storage->remove(key, false);
    });
}

void AbstractStorageService::storeAll(const QList<StorageEntry> &entries, bool external)
{
    // 对位基准 storeAll()：暂停事件，逐条 store。
    withPausedEmitters([&]() {
        for (const StorageEntry &entry : entries)
        {
            if (IStorage *storage = getStorage(entry.scope))
            {
                updateKeyTarget(entry.key, entry.scope, entry.target, external);
                storage->set(entry.key, entry.value, external);
            }
        }
    });
}

QStringList AbstractStorageService::keys(StorageScope scope) const
{
    // 对位基准 keys()：无 target 过滤时返回后端 items 的键表。
    IStorage *storage = getStorage(scope);
    if (!storage)
        return {};
    return storage->items().keys();
}

void AbstractStorageService::flush()
{
    // 对位基准 flush()：发射 willSaveState，逐 scope 刷新。当前仅 Application/Workspace 有后端。
    emitWillSaveState(WillSaveStateReason::None);
    for (const StorageScope scope : {StorageScope::Application, StorageScope::Workspace})
        if (IStorage *storage = getStorage(scope))
            storage->flush();
}

bool AbstractStorageService::isNew(StorageScope scope) const
{
    // 对位基准 isNew：后端无存储文件时为真。本仓由 FileStorage 在其 items 里以标记键承载；
    // 骨架统一从 getKeyTargets 读标记，无后端时按新存储处理。
    IStorage *storage = getStorage(scope);
    if (!storage)
        return true;
    return storage->get(TARGET_KEY, QString()).isEmpty();
}

void AbstractStorageService::initialize()
{
    // 对位基准 initialize()：模板方法，幂等，调 doInitialize() 由子类初始化后端。
    if (m_initialized)
        return;
    m_initialized = true;
    doInitialize();
}

void AbstractStorageService::emitDidChangeValue(StorageScope scope, const StorageChangeEvent &event)
{
    // 对位基准 emitDidChangeValue：TARGET_KEY 变化触发 didChangeTarget，其余触发 didChangeValue。
    if (event.key == TARGET_KEY)
    {
        emit didChangeTarget(StorageTargetChangeEvent{scope});
        return;
    }
    emit didChangeValue(StorageValueChangeEvent{scope, event.key, StorageTarget::USER, event.external});
}

void AbstractStorageService::emitWillSaveState(WillSaveStateReason reason)
{
    emit willSaveState(WillSaveStateEvent{reason});
}

void AbstractStorageService::updateKeyTarget(const QString &key, StorageScope scope, StorageTarget target,
                                             bool external)
{
    // 对位基准 updateKeyTarget：维护 TARGET_KEY 对应的 key→target JSON 映射。
    // 当前所有键都归 USER，映射不会变化，故不写回 TARGET_KEY（骨架保留，接 settings sync 后生效）。
    Q_UNUSED(key);
    Q_UNUSED(scope);
    Q_UNUSED(target);
    Q_UNUSED(external);
}

QJsonObject AbstractStorageService::getKeyTargets(StorageScope scope) const
{
    IStorage *storage = getStorage(scope);
    if (!storage)
        return {};
    const QString raw = storage->get(TARGET_KEY);
    if (raw.isEmpty())
        return {};
    return QJsonDocument::fromJson(raw.toUtf8()).object();
}

void AbstractStorageService::stopFlushWhenIdle()
{
    // 对位基准 stopFlushWhenIdle：本仓无空闲调度器（骨架保留）。
}

void AbstractStorageService::withPausedEmitters(const std::function<void()> &fn)
{
    // 对位基准 withPausedEmitters：暂停期间后端变更不逐个发射事件。
    // 当前 FileStorage 不主动发 didChangeStorage，故暂停只是标志位；接多后端后在此收口批量发射。
    m_emittersPaused = true;
    fn();
    m_emittersPaused = false;
}

} // namespace nextpilot::plotscope::storage
