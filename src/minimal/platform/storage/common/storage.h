#pragma once

// VSCode `IStorageService`（platform/storage/common/storage.ts）的最小对位。
//
// 职责：给"运行态/窗口状态"一个键值落点，与用户设置（configuration）分开——
// 官方的 settings.json 只放用户可编辑配置，UI 运行态一律走 storage。
//
// 与官方的差异（本仓约束）：
//   - scope 四个枚举值全部沿用官方；本仓单 profile，PROFILE / APPLICATION_SHARED 与
//     APPLICATION 落同一全局库（getStorage 分支已接通，接多 profile 时再拆库）。
//   - store 不带官方第 4 个参数 `StorageTarget`：本仓没有 settings sync / 用户级跨机存储，
//     target 无消费方；等出现消费者再加。
//   - 未提供 onDidChangeValue 事件：当前无消费者，等出现消费者再加（不给空壳 API）。
//   - flush 不带 `reason`：本仓只在关闭路径统一 flush，没有"因何保存"的分支。
//   - get 系列以空串/空对象兜底，不返回"未设置"：C++ 侧不为每个键引入 optional 返回。
// 实现 StorageService 在 storageService.h/.cpp（基准 platform/storage/common/storageService.ts）；
// 后端 SQLiteStorage 在 sqliteStorage.h/.cpp，落 state.vscdb + ItemTable，与基准 node 侧同介质。

#include "platform/instantiation/common/instantiation.h"

#include <QJsonObject>
#include <QJsonValue>
#include <QString>

namespace nextpilot::plotscope::storage {

// 对位基准 `IS_NEW_KEY`（platform/storage/common/storage.ts:16）：`isNew(scope)` 的判据键，
// 由 storage main 层在开库时写入（本仓 StorageService 对应 storageMain.ts:183-187）。
inline constexpr const char *IS_NEW_KEY = "__$__isNewStorageMarker";

// 对位基准 `StorageScope`（storage.ts:232，值沿用官方，避免语义错位）。
// 本仓单 profile：Profile / ApplicationShared 与 Application 落同一全局库（branch 骨架已接通），
// Workspace 落当前工作区库；接多 profile / 多工作区时再拆库（见 storageService.h）。
enum StorageScope
{
    ApplicationShared = -2, // 跨 profile、跨应用共享（本仓与 Application 同库）
    Application = -1,       // 跨工作区共享，落 User/globalStorage/state.vscdb
    Profile = 0,            // 用户 profile（本仓与 Application 同库）
    Workspace = 1,          // 当前工作区，落 User/workspaceStorage/<id>/state.vscdb
};

// 对位基准 `StorageTarget`（storage.ts:256）。当前无 settings sync / 跨机存储消费者，
// 保留枚举骨架不实现（AbstractStorageService 的 key-target 映射同样只建骨架）。
enum StorageTarget
{
    USER = 0,
    MACHINE = 1,
};

// 对位基准 `WillSaveStateReason`（storage.ts:20）。当前只在关闭路径统一 flush，
// 保留枚举骨架供以后区分保存原因。
enum WillSaveStateReason
{
    None = 0,
    Shutdown = 1,
};

// 对位基准 `IStorageEntry`（storage.ts:38），供 AbstractStorageService::storeAll 使用。
struct StorageEntry
{
    QString key;
    QJsonValue value;
    StorageScope scope = StorageScope::Workspace;
    StorageTarget target = StorageTarget::USER;
};

class IStorageService
{
public:
    virtual ~IStorageService() = default;

    virtual QString get(const QString &key, StorageScope scope, const QString &fallback = QString()) const = 0;
    virtual bool getBoolean(const QString &key, StorageScope scope, bool fallback) const = 0;
    virtual double getNumber(const QString &key, StorageScope scope, double fallback) const = 0;
    virtual QJsonObject getObject(const QString &key, StorageScope scope,
                                  const QJsonObject &fallback = QJsonObject{}) const = 0;

    // 只改内存；落盘由 flush（退出前的统一动作）负责，与官方语义一致。
    virtual void store(const QString &key, const QJsonValue &value, StorageScope scope) = 0;
    virtual void remove(const QString &key, StorageScope scope) = 0;
    virtual void flush() = 0;

    // 该 scope 本次启动前是否没有存储文件（官方 isNew，供"首次运行"分支）。
    virtual bool isNew(StorageScope scope) const = 0;
};

} // namespace nextpilot::plotscope::storage

namespace nextpilot::plotscope::instantiation {
template <> struct ServiceTypeTag<storage::IStorageService>
{
    static QString value() { return QStringLiteral("storageService"); }
};
} // namespace nextpilot::plotscope::instantiation

// 服务标识（对位 VSCode 各服务文件内 Extensions 常量；去 k 前缀）。
namespace nextpilot::plotscope::workbench {
namespace Extensions {
constexpr ::nextpilot::plotscope::instantiation::ServiceIdentifier<::nextpilot::plotscope::storage::IStorageService>
    StorageService{"storageService"};
} // namespace Extensions
} // namespace nextpilot::plotscope::workbench
