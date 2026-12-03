#pragma once

// 对位 VSCode workbench/common/contributions.ts：IWorkbenchContribution +
// IWorkbenchContributionsRegistry + WorkbenchContributionsRegistry 单文件。
// C++ 三类合一（基准同 ts），头源分离保留 contributions.cpp。

#include "platform/instantiation/common/instantiationService.h"
#include "workbench/services/lifecycle/common/lifecycle.h"
#include "workbench/common/editor/editorInput.h"
#include "editor/browser/services/contribution.h"

#include <QDebug>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

#include <memory>
#include <vector>

// VSCode `IWorkbenchContribution`（contributions.ts:20）的对位：空 marker interface。
// 基准原文只有 `// Marker Interface`，没有任何方法——依赖经构造函数注入
// （`registerWorkbenchContribution2(id, ctor, phase)` 的 ctor 由 InstantiationService
// 用 ServicesAccessor 解析），生命周期由实例实现 `base::IDisposable`，registry 用
// `isDisposable` 判定后纳入回收（对位基准 safeCreateContribution 的 isDisposable 分支）。
//
// 装配途径有两种，产物统一是本接口（都是工作台贡献）：`registerWorkbenchContribution2`
// 用带 ServicesAccessor 的工厂在构造时注入；`registerExtension` 用工厂创建后由
// ExtensionService 在激活阶段注入。src/contrib 的业务底座是 plotscope 工作台贡献的
// 基底，随产品编译装配，与 minimal 的 Settings/FileExplorer 同为 contribution。

namespace nextpilot::plotscope::workbench {

class IWorkbenchContribution
{
public:
    virtual ~IWorkbenchContribution() = default;
    // Marker Interface：无方法（对位基准 contributions.ts:20）。
};

} // namespace nextpilot::plotscope::workbench

namespace nextpilot::plotscope::workbench {

// 对位 VSCode `IWorkbenchContributionsRegistry`：按阶段登记/实例化同进程贡献。
class IWorkbenchContributionsRegistry
{
public:
    virtual ~IWorkbenchContributionsRegistry() = default;

    // 对位 VSCode `registerWorkbenchContribution2(id, ctor, phase)`：id 是贡献的稳定身份，
    // 重复 id 拒绝登记并返回 false；诊断按 id 定位，不靠 phase 猜。
    virtual bool registerWorkbenchContribution(
        const QString &id,
        const nextpilot::plotscope::instantiation::SyncDescriptor<IWorkbenchContribution> &descriptor,
        LifecyclePhase phase) = 0;

    virtual void instantiate(nextpilot::plotscope::instantiation::InstantiationService &services,
                             LifecyclePhase phase) = 0;
};

} // namespace nextpilot::plotscope::workbench

namespace nextpilot::plotscope::workbench {

// 对位 VSCode `registerWorkbenchContribution2(id, ctor, phase)`：进程级登记面，
// 各 Workbench 组合根 的注册表在构造时复制这份清单。贡献实现随宿主编译/链接，
// 不需要产品入口逐个 include 或传回调。
void registerWorkbenchContribution2(
    const QString &id, const nextpilot::plotscope::instantiation::SyncDescriptor<IWorkbenchContribution> &descriptor,
    LifecyclePhase phase);

class WorkbenchContributionsRegistry final : public IWorkbenchContributionsRegistry
{
public:
    WorkbenchContributionsRegistry();
    ~WorkbenchContributionsRegistry() override;

    bool registerWorkbenchContribution(
        const QString &id,
        const nextpilot::plotscope::instantiation::SyncDescriptor<IWorkbenchContribution> &descriptor,
        LifecyclePhase phase) override;
    void instantiate(nextpilot::plotscope::instantiation::InstantiationService &services,
                     LifecyclePhase phase) override;

    // 按实例化逆序 dispose，并清空实例表；供组合根在 Workbench 销毁前显式调用。
    void disposeAll();

    int instantiatedCount() const { return static_cast<int>(m_instances.size()); }
    QStringList diagnostics() const { return m_diagnostics; }

private:
    struct Entry
    {
        QString id;
        std::shared_ptr<const nextpilot::plotscope::instantiation::IDescriptor> descriptor;
        LifecyclePhase phase = LifecyclePhase::Starting;
        bool instantiated = false;
    };

    std::vector<Entry> m_entries;
    std::vector<std::unique_ptr<IWorkbenchContribution>> m_instances;
    QStringList m_diagnostics;
};

// 对位 VSCode `export const WorkbenchContributionsRegistry`：模块级单例，不是服务。
// 对位基准 `WorkbenchContributionsRegistry.INSTANCE`（进程级单例）。
WorkbenchContributionsRegistry &workbenchContributionsRegistry();

} // namespace nextpilot::plotscope::workbench

// === contributes 契约数据结构（并入自 ContributionParser.h，基准同在 contributions.ts）===
namespace nextpilot::plotscope::workbench {

// Ribbon 页签声明。对位 VSCode menusExtensionPoint.ts 的 place（menubar/<pageId>）
// 与 actions.ts 的 MenuId；pageId 是本仓 Ribbon 布局常量，工作台不解析业务语义。
struct RibbonPageDescriptor
{
    QString id;
    QString label;
    int order = 0;
    QString provider; // 归属（mount 时 stamp；卸载按 provider 整批撤，沿用 UiAction/ActivityItem 同名）
    QString when;     // 页级可见条件（VSCode contributes 原生键名；空 = 恒真，求值归命令层）
};

// Ribbon 分组声明。对位 actions.ts 的 IMenuItem.group（组 id）；pageId 指回 RibbonPageDescriptor.id。
struct RibbonGroupDescriptor
{
    QString id;
    QString label;
    QString pageId;
    int order = 0;
    QString provider; // 归属（mount 时 stamp；卸载按 provider 整批撤）
};

// 动态动作提供器声明：slotId -> provider 对象指针（借用）。变化经
// contributes.commands[] —— 键名照 VSCode（command/title/category/icon），order 为本仓排序扩展。
struct ContributedCommand
{
    QString command; // 全局唯一 id
    QString title;
    QString category; // 命令面板分组标题
    QString icon;     // iconId；未注册用占位图标（M3 的 icons 键落地后校验）
    int order = 0;
};

// contributes.menus.commandPalette[] —— 条目 {command, group, when}。
struct CommandPaletteMenuItem
{
    QString command; // 指向 commands[].command
    QString group;   // "group@N"，排序归外壳
    QString when;    // 上下文表达式，只存串，求值归命令层
};

// contributes.menus 其余 place[]（§3.0.1 固定枚举）：
//   editor/context | view/title | view/item/context | menubar/<pageId> | statusbar
// 条目 {command, group, when}；label/icon/order 为本仓呈现扩展（VSCode 用命令 title）。
// place 存原串；menubar/<pageId> 的 pageId 由外壳按 place 查页，不解析业务 id。
struct ContributedMenuItem
{
    QString place;
    QString command;
    QString group;
    QString when;
    QString label;
    QString icon;
    int order = 0;
};

// contributes.viewsContainers[] —— VSCode 视图容器（activity bar 入口）。
// area 只认 sidebar/bottom/auxiliary（§3.0.12 中央区只接受编辑器）；
// 本仓 ribbon 页签也经此声明（area="ribbon"），因为它是容器不是内容。
struct ContributedViewContainer
{
    QString id; // 全局唯一
    QString title;
    QString area; // sidebar | bottom | auxiliary | activitybar | ribbon
    QString icon;
    int order = 0;
    QString owner; // 声明者归属（parse 不填；ViewsRegistry::declare 时写）

    // Activity Bar 入口（area=activitybar）的归属字段；普通 sidebar/bottom/auxiliary/ribbon
    // 容器留空。A0-M6b 前挂在 ActivityItem 上，现由容器承载：ActivityItem 只描述入口外观，
    // 归属绑定归容器声明，工作台/装配期只消费不解析业务语义。
    QStringList panelTypes;          // 属于本 activity 的面板类型 id
    QString centralEditor;           // 点击后打开的中央编辑器 viewType（空=不动中央）
    IResourceEditorInput centralRef; // 中央编辑器资源引用（owner 构造，工作台只消费不解析）
    QString ribbonPage;              // 点击后切到的 ribbon 页 id
};

// contributes.views[] —— 视图（面板），container 指向 viewsContainers[].id。
struct ContributedView
{
    QString id; // 全局唯一
    QString name;
    QString container; // 所属 viewsContainers[].id
    QString icon;      // 对位 ViewDescriptor.iconPath；纯名字，不带 `:/`、不带扩展名
    QString when;
    int order = 0;
    QString owner; // 声明者归属（parse 不填；ViewsRegistry::declare 时写）
};

// contributes.colors[] —— 语义色 token（原 IUiContext 主题 token 声明迁此）。
struct ContributedColor
{
    QString id;    // 语义名，如 "plot.cursor"
    QString dark;  // #RRGGBB
    QString light; // #RRGGBB
};

// contributes.statusbar[] —— 状态栏项声明。定位元数据 id/alignment/priority 对位基准
// addEntry(entry, id, alignment, priority) 的入参（statusbarPart.ts:59），内容与基准 IStatusbarEntry 同形。
struct ContributedStatus
{
    QString id;                                              // addEntry 的 id 参数
    StatusbarAlignment alignment = StatusbarAlignment::LEFT; // addEntry 的 alignment 参数
    int priority = 0;                                        // addEntry 的 priority 参数
    QString when;                                            // 可见性表达式（空=总是显示）
    QString icon;                                            // Qt 图标名（基准用 $(icon) 内联 text，形式差异）
    IStatusbarEntry entry;                                   // 基准内容契约
};

// contributes.customEditors[] —— VSCode 自定义编辑器声明。
// viewType 全局唯一（先 parser 内去重、跨 owner 由 ExtensionRegistry mount 诊断）；
// selector 按 mime 或 filenamePattern 匹配资源，工作台据此选编辑器，不解释业务。
struct ContributedEditorSelector
{
    QString mime;            // 如 "application/x-pschema"；与 filenamePattern 二选一
    QString filenamePattern; // 如 "*.pschema"（简单 glob）
};

struct ContributedCustomEditor
{
    QString viewType; // 全局唯一，registerEditorProvider 的对位键
    QString displayName;
    QList<ContributedEditorSelector> selector;
    int priority = 0; // 多个编辑器都能打开时，大者优先
    QString owner;    // 声明者归属（parse 不填；EditorResolverService::declare 时写）
};

// contributes.configuration[] —— 设置属性声明（设置 UI 归工作台 Settings editor）。
// key 是全局扁平点号键（如 "plot.lineWidth"）；scope 缺省 window（VSCode ConfigurationScope
// 六值域）；字段白名单 §4.1，禁 tab/section/horizontal 布局节点——排版归工作台（§5）。
struct ConfigurationPropertySchema
{
    QString key;  // settings 存储键原文（点号键或 app/ 前缀键皆可；parser 内去重，
                  // 跨 owner 由 ExtensionRegistry mount 诊断）
    QString type; // boolean | number | string | object | array（enum 用 enumValues 表达）
    QJsonValue defaultValue;
    QStringList enumValues;
    QStringList enumDescriptions;
    double minimum = 0.0; // hasMinimum/hasMaximum 区分「未给」与「给了 0」（数值控件用）
    bool hasMinimum = false;
    double maximum = 0.0;
    bool hasMaximum = false;
    QString pattern;
    QString description;
    QString markdownDescription;
    QString scope; // VSCode ConfigurationScope 六值（缺省 window），参与合并分层
    int order = 0;
    QString editPresentation; // "multiline" → 多行控件（§5）
    QString category;         // §3.0.7：设置目录分组标题
};

// 一组设置（VSCode contributes.configuration 的一个条目）：设置目录按 (order, title) 排。
struct ConfigurationNode
{
    // 对位基准 IConfigurationNode.id?（configurationRegistry.ts:368）；基准 TOC 以
    // g.id === anchorId 定位分组（settingsEditor2.ts:1666），本仓 openSettings(section) 沿用同一语义。
    QString id;
    QString title;
    QString iconId;
    int order = 0;
    QList<ConfigurationPropertySchema> properties; // 只留整条校验通过的属性
};

// 一个 owner 解析后的 contributes 表（全文唯一名）。
struct ContributesDoc
{
    QString owner;
    QList<ContributedCommand> commands;
    QList<CommandPaletteMenuItem> commandPalette;

    // M2 新增（M1 恒为空，向后兼容）。
    QList<ContributedViewContainer> viewContainers;
    QList<ContributedView> views;
    QList<ContributedMenuItem> menuItems;
    QList<ContributedColor> colors;

    // M3-a 新增（M2 恒为空，向后兼容）。
    QList<ContributedCustomEditor> customEditors;

    // M3-b 新增（M3-a 恒为空，向后兼容）。
    QList<ConfigurationNode> configurations;

    // 内置扩展（原模块）代码侧 UI 声明：ribbon 页/组/动作/活动/主题令牌/状态栏条目/动态提供器。
    // 对位 menusExtensionPoint.ts（menus 的 place/group）与 actions.ts（MenuId/MenuItem.group）。
    // manifest 解析的 contributes.statusbar 条目解析后转成 ContributedStatus 收进 statuses，
    // 运行时只认这一份声明（StatusbarService 注册与卸载都走它）；内容契约是 IStatusbarEntry。
    QList<RibbonPageDescriptor> ribbonPages;
    QList<RibbonGroupDescriptor> ribbonGroups;
    QList<UiAction> actions;
    QList<ActivityItem> activities;
    QList<ThemeTokenSpec> themeTokens;
    QList<ContributedStatus> statuses;

    bool isEmpty() const
    {
        return commands.isEmpty() && commandPalette.isEmpty() && viewContainers.isEmpty() && views.isEmpty() &&
               menuItems.isEmpty() && colors.isEmpty() && customEditors.isEmpty() && configurations.isEmpty() &&
               ribbonPages.isEmpty() && ribbonGroups.isEmpty() && actions.isEmpty() && activities.isEmpty() &&
               themeTokens.isEmpty() && statuses.isEmpty();
    }
};

// 一条诊断：keyPath 如 "menus.view/title[2]" / "commands[1].command"。
struct ParseIssue
{
    QString keyPath;
    QString message;
};

struct ParseResult
{
    bool ok = true; // 无 issue 才为 true
    QList<ParseIssue> issues;
    ContributesDoc doc;
};

// 单次解析、无副作用。contributes 为已取出的 contributes 对象，owner 为声明者 id。
ParseResult parseContributes(const QJsonObject &contributes, const QString &owner);

} // namespace nextpilot::plotscope::workbench
