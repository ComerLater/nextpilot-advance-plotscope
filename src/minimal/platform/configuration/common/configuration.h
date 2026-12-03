#pragma once

#include "workbench/common/contributions/ContributionParser.h" // ConfigurationNode（纯数据）
#include "platform/instantiation/common/ServiceIdentifier.h"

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

// VSCode IConfigurationService 的实现（ConfigurationService）：**app 唯一的持久化出口**。
//
// 设计要点：
//   - 分层键空间：完整键 = "<scope前缀>/<相对路径>"，如 "app/theme"、"ws/window/geometry"；
//   - 类型化读写：QVariant 承载，但只有 JSON 可序列化的类型会落盘；
//   - 变更信号：任何写入都发 changed(scope, key)，上层可订阅；
//   - 原子落盘：先写临时文件再改名，避免半截文件；
//   - **不存 QWidget**：序列化由各贡献方自己负责（core 只存 JSON 文本）——
//     于是 core 保持无 Widgets 依赖，headless 依然可用；
//   - **不知道"恢复"是什么**：它只存取；恢复是上层的编排（见 ARCHITECTURE.md §10）。
//
// 单层实现：QSettings 封装 + 显式作用域 + 变更通知，key 集中登记在本文件。
class ConfigurationService : public QObject
{
    Q_OBJECT
public:
    // filePath 为空时使用内存存储（测试与 headless 用）。
    explicit ConfigurationService(const QString &filePath = QString(), QObject *parent = nullptr);

    // --- 原始读写 ---
    QVariant value(const QString &key, const QVariant &defaultValue = {}) const;
    void setValue(const QString &key, const QVariant &value);
    void remove(const QString &key);
    bool contains(const QString &key) const;
    QStringList keys() const;
    QStringList keysIn(ConfigurationScope scope) const;

    // --- 作用域便捷读写（自动拼前缀）---
    QString scopedKey(ConfigurationScope scope, const QString &relative) const;
    QVariant scopedValue(ConfigurationScope scope, const QString &relative, const QVariant &defaultValue = {}) const;
    void setScopedValue(ConfigurationScope scope, const QString &relative, const QVariant &value);
    void removeScoped(ConfigurationScope scope, const QString &relative);

    // --- JSON 块（复杂结构走这里：布局、曲线属性）---
    bool setJson(ConfigurationScope scope, const QString &relative, const QJsonObject &object);
    QJsonObject json(ConfigurationScope scope, const QString &relative) const;

    // --- 落盘 ---
    bool flush(QString *err = nullptr); // 原子写盘
    void load();                        // 从磁盘读入
    QString filePath() const { return m_filePath; }
    bool isPersistent() const { return !m_filePath.isEmpty(); }

Q_SIGNALS:
    // 任一键变化（scope 为该键所属作用域；跨作用域时取首个匹配）。
    void changed(int scope, const QString &key);
    void flushed();

private:
    void loadFromDisk();
    bool saveToDisk(QString *err) const;

    QString m_filePath;
    QHash<QString, QVariant> m_values;
};

} // namespace nextpilot::plotscope::configuration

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
