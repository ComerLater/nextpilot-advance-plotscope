#pragma once

// actions.h —— 对位 VSCode src/vs/platform/actions/common/actions.ts。
// 该文件在基准同时定义 MenuId(actions.ts:96) / IMenuItem / MenuRegistry(actions.ts:530)，
// 本仓按管理员 52586169 第1步把 MenuId.h + MenuRegistry.h 并入此处，不另立文件。
// 类名/方法签名保持 PascalCase 不变。

#include <QHash>
#include <QList>
#include <QMetaObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <functional>
#include "base/common/errors.h"
#include "base/common/lifecycle.h"
#include "platform/commands/common/commands.h"
#include "platform/keybinding/common/keybindingsRegistry.h"
#include "platform/instantiation/common/instantiation.h"

namespace nextpilot::plotscope::workbench {

// 菜单标识（VSCode `src/vs/platform/actions/common/actions.ts` 的 `MenuId`）。
//
// 值域只允许本文件里的形态：`menubar/<pageId>`、`view/title` 等固定 id。
// 过去工作台里拼的 RibbonPage 页路径字符串一律作废——RibbonPage 只是 TitlebarPart 内部控件名。
struct MenuId
{
    // 菜单栏某一页：`menubar/<pageId>`，pageId 来自 contributes，与 `dock()` / openView 同源。
    static QString menubar(const QString &pageId);

    // 容器标题栏（VSCode `MenuId.ViewContainerTitle`）。
    static QString viewContainerTitle();

    // 视图标题栏（VSCode `MenuId.ViewTitle`）。
    static QString viewTitle();

    // 视图项右键（VSCode `MenuId.ViewItemContext`）。
    static QString viewItemContext();
};

} // namespace nextpilot::plotscope::workbench

namespace nextpilot::plotscope::workbench {

// 菜单注册表（VSCode `src/vs/platform/actions/common/actions.ts` 的 `MenuRegistry`）。
//
// VSCode 形态：贡献在激活时静态登记菜单项（`appendMenuItem(menuId, item)`），
// 读取用 `getMenuItems(menuId)`，变更发 `onDidChangeMenu` 事件。
// 菜单不是动态数据源：没有 per-menu provider、没有工作台侧注册。
// 本类不创建 QAction、不渲染——那是 gui 层 ActionBar / Part 的事。
// VSCode `IMenuItem`：动作本身 + 可选 group（同一菜单内的分组，VSCode 原字段）。
// SARibbon 的「组」只是渲染容器，读回时按 group 聚合，不另造层级类型。
struct IMenuItem
{
    QString command; // VSCode `IMenuItem.command`：命令 id，动作由命令层解析
    QString group;   // VSCode `IMenuItem.group`
    QString when;    // VSCode `IMenuItem.when`（可见性条件；空 = 恒真，求值归命令层）
    QVariant value;  // VSCode `IMenuItem.command` 的参数值（可选）
    int order = 0;   // 菜单内排序（本仓 Ribbon renderer 用）
    QString owner;   // 本仓卸载归属（VSCode 用 IDisposable）
    QString label;   // 本仓呈现扩展：菜单项显式标题；空 = 取 command metadata.title
    QString icon;    // 本仓呈现扩展：菜单项显式图标；空 = 取 command metadata.icon

    // 呈现侧键：旧 `UiAction.id` 与 `commandId` 分离的等价面。`actionId` 空时退回
    // `command`（VSCode 仅有 command，二者同值）；有值时按钮/图库/快捷键共用它，
    // 同一 command 可由多个 action 入口引用而不被菜单去重吃掉。
    QString actionId;
    bool checkable = false; // 切换态按钮（网格/边框/图例/工具模式）
    bool large = false;     // 显式声明主入口（Ribbon 大按钮）
    QString galleryGroup;   // 非空则进图库，按组名聚合
};

inline QString menuItemActionId(const IMenuItem &item)
{
    return item.actionId.isEmpty() ? item.command : item.actionId;
}

// 菜单/组只剩**展示元数据**（标题、顺序），不含任何命令：
// - 菜单 = VSCode menubar 的一个顶层菜单（`MenuId::menubar(pageId)`），标题/顺序在 VSCode 里
//   由 menubar 控件持有；本仓 Ribbon 是同一批菜单的另一个 renderer，所以把标题/顺序登记在此。
// - 组 = `IMenuItem.group` 的显示名与顺序。VSCode 的 menubar 不给组标题（ribbon 才有），
//   这是本仓 Ribbon renderer 需要的展示信息，与命令声明严格分离。
//
// 判据（不许违反）：命令只经 `appendMenuItem` 登记一次；`registerMenu` / `registerMenuGroup`
// 永远不带命令、不带回调、不维护条目列表。命令元数据归 `commands::CommandsRegistry`。

struct MenuSpec
{
    QString menuId;
    QString title;
    int order = 0;
    QString owner;
};

struct MenuGroupSpec
{
    QString menuId;
    QString group;
    QString title;
    int order = 0;
    QString owner;
};

class MenuRegistry : public QObject
{
    Q_OBJECT

public:
    explicit MenuRegistry(QObject *parent = nullptr);

    // `MenuRegistry.appendMenuItem(menuId, item)`：VSCode 原签名；item.owner 用于卸载时整批撤销。
    // 同 menuId 同 id 先到者为准。
    void appendMenuItem(const QString &menuId, const IMenuItem &item);

    // 撤销某 owner 在 menuId 下的登记（扩展卸载路径）。
    int removeMenuItems(const QString &menuId, const QString &owner);
    // 按 owner 跨菜单整批撤（扩展卸载路径）。
    int removeMenuItemsByOwner(const QString &owner);

    // `MenuRegistry.getMenuItems`：登记顺序，同 id 只出第一条。
    QList<IMenuItem> getMenuItems(const QString &menuId) const;

    // 菜单与组的展示元数据（无命令）：登记/撤销/读回。
    void registerMenu(const QString &menuId, const QString &title, int order, const QString &owner);
    void registerMenuGroup(const QString &menuId, const QString &group, const QString &title, int order,
                           const QString &owner);
    int removeMenuMetadata(const QString &owner);
    QList<MenuSpec> menus() const;
    QList<MenuGroupSpec> menuGroupsOf(const QString &menuId) const;

    // `onDidChangeMenu`：只在该 menuId 变更时回调。
    QMetaObject::Connection onDidChangeMenu(const QString &menuId, std::function<void()> listener);

signals:
    void menuChanged(const QString &menuId);

private:
    QHash<QString, QList<IMenuItem>> m_items;
    QHash<QString, MenuSpec> m_menus;  // menuId -> spec
    QList<MenuGroupSpec> m_menuGroups; // 按登记序
};

// 对位 VSCode `export const MenuRegistry`：模块级单例，不是服务。
// 对位基准 `MenuItem`/`MenuRegistry` 的进程级登记面。
MenuRegistry &menuRegistry();

// ---- Action2 / registerAction2（对位 vs/platform/actions/common/actions.ts:760-874）----
// VSCode 用一个 descriptor 同时声明命令、菜单、快捷键、命令面板入口，registerAction2
// 把它拆成 CommandsRegistry.registerCommand + MenuRegistry.appendMenuItem + 元数据三处登记。

struct Action2MenuItem
{
    QString menuId; // VSCode MenuId（本仓 `menubar/<pageId>` 等字符串）
    QString group;  // IMenuItem.group
    QString when;   // precondition/when
    QString label;
    QString icon;
    int order = 0;
    bool large = false;
};

// 对位 `IAction2Options`（title/category/f1/menu/keybinding 合并后的 descriptor）。
struct Action2Descriptor
{
    QString id;       // 命令 id
    QString title;    // ICommandAction.title
    QString category; // ICommandAction.category
    QString icon;
    QString shortcut; // keybinding（字符串，注册进 KeybindingsRegistry 由调用方处理）
    QString when;     // precondition
    bool f1 = false;  // 是否进命令面板
    QList<Action2MenuItem> menu;
};

// 对位 `abstract class Action2`（actions.ts:815-818）：desc + run(accessor, args)。
class IAction2
{
public:
    virtual ~IAction2() = default;
    virtual const Action2Descriptor &descriptor() const = 0;
    virtual ::nextpilot::plotscope::foundation::Result<QVariant>
    run(const ::nextpilot::plotscope::instantiation::ServicesAccessor &accessor, const QVariantMap &args) = 0;
};

// 对位 `registerAction2(ctor)`（actions.ts:821-874）：descriptor 拆成命令 handler
// （首参 accessor）+ 命令元数据 + 每个 menu 的菜单项 + 键位规则四处登记，返回 disposable。
// keybindings 对位基准 `KeybindingsRegistry.registerKeybindingRule`：本仓键位注册表由
// 组合根持有，显式注入（基准从模块单例取）。descriptor 有 shortcut 时注册一条键位规则，
// when 取 precondition——对位基准 `and(command.precondition, keybinding.when)`，本仓
// shortcut 无独立 when，等价于 and(precondition, "") = precondition。
::nextpilot::plotscope::base::IDisposable *
registerAction2(IAction2 *action, ::nextpilot::plotscope::commands::CommandsRegistry &commands, MenuRegistry &menus,
                ::nextpilot::plotscope::commands::KeybindingsRegistry &keybindings);

} // namespace nextpilot::plotscope::workbench
