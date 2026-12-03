#pragma once

#include "workbench/common/contributions.h" // ConfigurationNode（纯数据）
#include "platform/instantiation/common/instantiation.h"

#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariant>

namespace nextpilot::plotscope::configuration {

// 键的作用域。三种性质不同的东西，但走同一个存储。
//
//   Application 用户偏好，跨工作区（主题、语言、默认目录、启用的扩展）
//   Workspace   会话状态，可恢复（窗口几何、dock 排列、最近打开的源）
//   Resource    具体资源（文件/工作区），可分享（plot 布局、曲线样式、时间窗）
//
// 分域不是为了隔离数据，而是为了让"何时存、何时恢复、要不要跟随用户"
// 这件事有明确归属。
enum class ConfigurationScope
{
    Application,
    Workspace,
    Resource
};

// ConfigurationService 实现（底层持久化存储）见 configurationService.h/.cpp。
// VSCode `configuration.ts` 只留接口，实现类在 `configurationService.ts`；本文件对齐前者。
// 前置声明供下方 Extensions 服务标识引用（标识指向实现类，非接口）。
class ConfigurationService;

} // namespace nextpilot::plotscope::configuration

// 显式 ServiceTypeTag 特化：标识只靠声明即可解析，避免 ServicesAccessor::get 实例化
// typeid(T) 时要求完整类型（与 environment.h / notification.h 同款做法）。
namespace nextpilot::plotscope::instantiation {
template <> struct ServiceTypeTag<configuration::ConfigurationService>
{
    static QString value() { return QStringLiteral("vscode.configuration"); }
};
} // namespace nextpilot::plotscope::instantiation

// === workbench 侧配置读回接口（对位 configuration.ts 的 IConfigurationService 消费面）===
namespace nextpilot::plotscope::workbench {

// 单层来源（inspect 用）：value 为 Undefined 表示该层未显式设置。
struct ConfigurationLayer
{
    QJsonValue value;
    bool set = false;
};

// 键的全景视图：每层来源 + 声明默认值 + 合并结果 + 声明者。
struct ConfigurationInspect
{
    QString key;
    bool declared = false;        // 是否仍在某 owner 的 configuration 声明中
    QString declaredOwner;        // 声明者（未声明为空串）
    QString scope;                // 声明的 VSCode ConfigurationScope（决定哪些层参与合并）
    ConfigurationLayer user;      // ConfigurationScope::Application
    ConfigurationLayer workspace; // ConfigurationScope::Workspace
    ConfigurationLayer document;  // ConfigurationScope::Resource
    QJsonValue defaultValue;      // 声明默认值（未声明 = Undefined）
    QJsonValue effective;         // scope 允许的最外层 ← … ← user ← default
};

class IConfigurationService
{
public:
    virtual ~IConfigurationService() = default;

    // 设置目录（声明面读回，跨 owner；目录排序 (order, title) 归工作台/渲染层）。
    virtual QList<nextpilot::plotscope::workbench::ConfigurationNode> configurations() const = 0;

    // 分层写入：value 为 Undefined 即清除该层覆盖。只落 ConfigurationService，别无出口；
    // 未声明键允许写入（残留值保留但不生效 + 诊断）。
    virtual void setUserValue(const QString &key, const QJsonValue &value) = 0;
    virtual void setWorkspaceValue(const QString &key, const QJsonValue &value) = 0;
    virtual void setDocumentValue(const QString &key, const QJsonValue &value) = 0;

    // 合并读：document ← workspace ← user ← 声明默认值；未声明且无残留 → Undefined。
    virtual QJsonValue effectiveValue(const QString &key) const = 0;

    // 每层来源全景（设置页"哪层覆盖了谁"的数据源）。
    virtual ConfigurationInspect inspect(const QString &key) const = 0;

    // 单键复位：清 user/workspace/document 三层覆盖（默认值是声明数据，不可写）。
    virtual void reset(const QString &key) = 0;

    // 诊断：旧 config/ 命名空间里仍有不在任何声明中的值 →
    // 「残留值保留但不生效」。纯状态推导（读时算），不依赖卸载时序。
    struct Diagnostic
    {
        QString key;
        QString message;
    };
    virtual QList<Diagnostic> diagnostics() const = 0;
};

} // namespace nextpilot::plotscope::workbench

// 服务标识（对位 VSCode 各服务文件内 Extensions 常量；去 k 前缀）。
namespace nextpilot::plotscope::workbench {
namespace Extensions {
constexpr ::nextpilot::plotscope::instantiation::ServiceIdentifier<
    ::nextpilot::plotscope::configuration::ConfigurationService>
    ConfigurationService{"vscode.configuration"};
} // namespace Extensions
} // namespace nextpilot::plotscope::workbench
