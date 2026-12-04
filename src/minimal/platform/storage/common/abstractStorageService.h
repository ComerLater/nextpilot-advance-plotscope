#pragma once

// 对位 VSCode `platform/storage/common/storage.ts:330 AbstractStorageService`。
// 基准把这个类作为 IStorageService 的通用实现骨架：get/getBoolean/getNumber/getObject/
// store/remove/keys/storeAll/flush/initialize 的具体逻辑都在这里，全部经 getStorage(scope)
// 转发给后端 IStorage；子类只实现少数钩子（doInitialize/getStorage/getLogDetails/switch*）。
//
// 本仓 1:1 承载结构与契约；C++ 适配点：
//   - 基准 Promise 异步 → 同步返回（headless 单线程）
//   - 基准 Emitter/事件 → Qt signal（onDidChangeValue/onDidChangeTarget/onWillSaveState）
//   - 基准 Disposable → QObject 父子生命周期
//
// 当前实现范围（用户裁定：骨架先立，功能不全用注释标明，以后接后端不改结构）：
//   - 已实现：get 系列 / store / remove / keys / storeAll / flush / initialize 骨架，
//     经 getStorage(scope) 转发；事件信号已声明。
//   - 未实现（骨架保留，无消费者）：key-target 映射（StorageTarget）、空闲调度 flushWhenIdle、
//     switchToProfile/switchToWorkspace、onDidChangeTarget 的触发。PROFILE/ApplicationShared
//     scope 的后端由子类决定，当前 FileStorage 子类只提供 Application/Workspace。

#include "platform/storage/common/storage.h"
#include "platform/storage/common/storageBackend.h"

#include <QJsonObject>
#include <QJsonValue>
#include <QObject>
#include <QString>
#include <QStringList>

#include <functional>

namespace nextpilot::plotscope::storage {

// 对位基准 IStorageValueChangeEvent（storage.ts:269）。
struct StorageValueChangeEvent
{
    StorageScope scope = StorageScope::Workspace;
    QString key;
    StorageTarget target = StorageTarget::USER;
    bool external = false;
};

// 对位基准 IStorageTargetChangeEvent（storage.ts:299）。
struct StorageTargetChangeEvent
{
    StorageScope scope = StorageScope::Workspace;
};

// 对位基准 IWillSaveStateEvent（storage.ts:26）。
struct WillSaveStateEvent
{
    WillSaveStateReason reason = WillSaveStateReason::None;
};

// 对位基准 AbstractStorageService extends Disposable implements IStorageService。
class AbstractStorageService : public QObject, public IStorageService
{
    Q_OBJECT
public:
    explicit AbstractStorageService(QObject *parent = nullptr);
    ~AbstractStorageService() override = default;

    // ---- 基准事件（Qt signal 承载）----
    Q_SIGNAL void didChangeValue(const StorageValueChangeEvent &event);
    Q_SIGNAL void didChangeTarget(const StorageTargetChangeEvent &event);
    Q_SIGNAL void willSaveState(const WillSaveStateEvent &event);

    // ---- IStorageService 通用实现（对位基准 AbstractStorageService 的具体方法）----
    QString get(const QString &key, StorageScope scope, const QString &fallback = QString()) const override;
    bool getBoolean(const QString &key, StorageScope scope, bool fallback) const override;
    double getNumber(const QString &key, StorageScope scope, double fallback) const override;
    QJsonObject getObject(const QString &key, StorageScope scope,
                          const QJsonObject &fallback = QJsonObject{}) const override;
    void store(const QString &key, const QJsonValue &value, StorageScope scope) override;
    void remove(const QString &key, StorageScope scope) override;
    void flush() override;
    bool isNew(StorageScope scope) const override;

    // 对位基准 storeAll(entries, external)：批量存，先暂停事件再统一发射。
    void storeAll(const QList<StorageEntry> &entries, bool external = false);

    // 对位基准 keys(scope, target?)：返回该 scope 的键表。
    QStringList keys(StorageScope scope) const;

    // 对位基准 initialize()：模板方法，调 doInitialize() 由子类初始化后端。
    void initialize();

protected:
    // ---- 基准 abstract 钩子（子类必须实现）----
    virtual bool hasScope() const = 0;
    virtual void doInitialize() = 0;
    virtual IStorage *getStorage(StorageScope scope) const = 0;
    virtual QString getLogDetails(StorageScope scope) const = 0;
    virtual void switchToProfile(bool preserveData) = 0;
    virtual void switchToWorkspace(bool preserveData) = 0;

    // ---- 基准 protected 骨架（当前实现范围见文件头注释）----
    virtual bool shouldFlushWhenIdle() const { return true; }
    void stopFlushWhenIdle();
    void emitDidChangeValue(StorageScope scope, const StorageChangeEvent &event);
    void emitWillSaveState(WillSaveStateReason reason);
    void updateKeyTarget(const QString &key, StorageScope scope, StorageTarget target, bool external = false);
    QJsonObject getKeyTargets(StorageScope scope) const;

private:
    // 对位基准 PauseableEmitter 的 pause/resume：批量变更期间暂停事件。
    void withPausedEmitters(const std::function<void()> &fn);
    bool m_emittersPaused = false;
    bool m_initialized = false;
};

} // namespace nextpilot::plotscope::storage
