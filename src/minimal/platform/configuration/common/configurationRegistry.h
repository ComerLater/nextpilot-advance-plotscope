#pragma once

// 对位 VSCode platform/configuration/common/configurationRegistry.ts：
// ConfigurationScope / IConfigurationPropertySchema / IConfigurationNode 集中于此。
// 三契约原先错放在 workbench/common/contributions.h 与 configuration.h，按 1:1
// 归位到基准 configurationRegistry 对应文件；namespace 归属差异属 C++ / TS 语言
// 差异（TS module vs C++ namespace），保留原 namespace 以免破坏语义与消费者。

#include <QJsonValue>
#include <QString>
#include <QStringList>

namespace nextpilot::plotscope::configuration {

// 对位基准 configurationRegistry.ts:193 ConfigurationScope。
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

} // namespace nextpilot::plotscope::workbench
