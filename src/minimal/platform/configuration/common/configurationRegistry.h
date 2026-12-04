#pragma once

// 对位 VSCode platform/configuration/common/configurationRegistry.ts：
// ConfigurationScope / IConfigurationPropertySchema / IConfigurationNode 集中于此。
// 三契约原先错放在 workbench/common/contributions.h 与 configuration.h，按 1:1
// 归位到基准 configurationRegistry 对应文件；namespace 归属差异属 C++ / TS 语言
// 差异（TS module vs C++ namespace），保留原 namespace 以免破坏语义与消费者。

#include "base/common/lifecycle.h" // IDisposable（Event 订阅句柄，语言差异承载）

#include <QHash>
#include <QJsonValue>
#include <QString>
#include <QStringList>

#include <functional>
#include <memory>
#include <vector>

namespace nextpilot::plotscope::configuration {

// 对位基准 configurationRegistry.ts:193 ConfigurationScope。
// 基准六值：APPLICATION/MACHINE/APPLICATION_MACHINE/WINDOW/RESOURCE/LANGUAGE_OVERRIDABLE
// （六值域，位标志语义）。本仓三值 Application/Workspace/Resource 对应三层持久化：
//   Application ← APPLICATION/APPLICATION_MACHINE（跨工作区用户偏好）
//   Workspace   ← MACHINE/WINDOW（窗口几何/dock/会话态）
//   Resource    ← RESOURCE/LANGUAGE_OVERRIDABLE（具体资源/工作区，可分享）
// 补六值会成空壳（本仓无对应六层存储），故保持三值映射，登记基准对位于此。
// 键的作用域：三种性质不同的东西走同一存储。
//   Application 用户偏好，跨工作区（主题、语言、默认目录、启用的扩展）
//   Workspace   会话状态，可恢复（窗口几何、dock 排列、最近打开的源）
//   Resource    具体资源（文件/工作区），可分享（plot 布局、曲线样式、时间窗）
// 分域不是为了隔离数据，而是让"何时存、何时恢复、要不要跟随用户"有明确归属。
enum class ConfigurationScope
{
    Application,
    Workspace,
    Resource
};

} // namespace nextpilot::plotscope::configuration

namespace nextpilot::plotscope::workbench {

// 对位基准 configurationRegistry.ts:225 IConfigurationPropertySchema。
// contributes.configuration[] —— 设置属性声明（设置 UI 归工作台 Settings editor）。
// key 是全局扁平点号键（如 "plot.lineWidth"）；scope 缺省 window，字段白名单，
// 禁 tab/section/horizontal 布局节点——排版归工作台。
struct IConfigurationPropertySchema
{
    QString key;  // settings 存储键原文（点号键或 app/ 前缀键皆可；parser 内去重）
    QString type; // boolean | number | string | object | array（enum 用 enumValues 表达）
    QJsonValue defaultValue;
    QStringList enumValues;
    QStringList enumDescriptions;
    double minimum = 0.0; // hasMinimum/hasMaximum 区分「未给」与「给了 0」
    bool hasMinimum = false;
    double maximum = 0.0;
    bool hasMaximum = false;
    QString pattern;
    QString description;
    QString markdownDescription;
    QString scope; // VSCode ConfigurationScope 值（缺省 window），参与合并分层
    int order = 0;
    QString editPresentation; // "multiline" → 多行控件
    QString category;         // 设置目录分组标题
};

// 对位基准 configurationRegistry.ts:368 IConfigurationNode。
// 一组设置（VSCode contributes.configuration 的一个条目）：目录按 (order, title) 排。
struct IConfigurationNode
{
    // id 对位基准 IConfigurationNode.id（configurationRegistry.ts:368）；基准 TOC 以
    // g.id === anchorId 定位分组，本仓 openSettings(section) 沿用同一语义。
    QString id;
    QString title;
    QString iconId;
    int order = 0;
    QList<IConfigurationPropertySchema> properties; // 只留整条校验通过的属性
};

// 对位基准 configurationRegistry.ts:225 IConfigurationPropertySchema（注册态，含基准
// IRegisteredConfigurationPropertySchema 的额外字段）。
struct IRegisteredConfigurationPropertySchema : IConfigurationPropertySchema
{
    bool policy = false;
    int orderRegistered = 0;
};

// 对位基准 configurationRegistry.ts:86 IConfigurationRegistry（工作台基础功能：
// 配置集中注册中心）。C++ 承载：Event 用 std::function 回调集合（语言差异），
// IStringDictionary 用 QHash<QString, ...>。保留工作台实际用到的核心方法对位；
// policy/agentHostSync 等深度机制本仓无对应物，属"暂时用不上不搬"。
class IConfigurationRegistry
{
public:
    virtual ~IConfigurationRegistry() = default;

    // 对位基准 registerConfiguration(configuration, validate=true)。
    virtual IConfigurationNode registerConfiguration(const IConfigurationNode &configuration, bool validate = true) = 0;
    // 对位基准 registerConfigurations(configurations, validate=true)。
    virtual void registerConfigurations(const QList<IConfigurationNode> &configurations, bool validate = true) = 0;
    virtual void deregisterConfigurations(const QList<IConfigurationNode> &configurations) = 0;
    virtual void registerOverrideIdentifiers(const QStringList &identifiers) = 0;
    virtual QList<IConfigurationNode> getConfigurations() const = 0;
    virtual QHash<QString, IRegisteredConfigurationPropertySchema> getConfigurationProperties() const = 0;
    virtual QStringList getOverrideIdentifiers() const = 0;

    // 对位基准 onDidSchemaChange: Event<void>。C++ 承载：订阅返回 IDisposable 句柄
    // （对齐基准 Event 订阅返回 Disposable），dispose 撤销本次订阅。
    using SchemaChangeCallback = std::function<void()>;
    virtual std::unique_ptr<base::IDisposable> onDidSchemaChange(SchemaChangeCallback callback) = 0;
};

// 对位基准 configurationRegistry.ts:ConfigurationRegistry 的 C++ 轻量实现（单例，
// headless 可链）：登记 contributes.configuration 节点，汇总扁平属性表供配置服务消费。
class ConfigurationRegistry final : public IConfigurationRegistry
{
public:
    static ConfigurationRegistry &instance();

    IConfigurationNode registerConfiguration(const IConfigurationNode &configuration, bool validate = true) override;
    void registerConfigurations(const QList<IConfigurationNode> &configurations, bool validate = true) override;
    void deregisterConfigurations(const QList<IConfigurationNode> &configurations) override;
    void registerOverrideIdentifiers(const QStringList &identifiers) override;
    QList<IConfigurationNode> getConfigurations() const override;
    QHash<QString, IRegisteredConfigurationPropertySchema> getConfigurationProperties() const override;
    QStringList getOverrideIdentifiers() const override;
    std::unique_ptr<base::IDisposable> onDidSchemaChange(SchemaChangeCallback callback) override;

private:
    ConfigurationRegistry() = default;
    void fireSchemaChanged();

    QList<IConfigurationNode> m_nodes;
    QStringList m_overrideIdentifiers;
    // 带唯一 id 的回调表：dispose 句柄可按 id 撤销本次订阅（对齐基准 Event 语义）。
    std::vector<std::pair<quint64, SchemaChangeCallback>> m_schemaChangeCallbacks;
    quint64 m_nextCallbackId = 1;
};

} // namespace nextpilot::plotscope::workbench
