#include "editor/browser/services/contribution.h"
#include "platform/actions/common/actions.h"
#include "platform/keybinding/common/keybindingsRegistry.h"
#include "base/browser/ui/actionbar/actionbar.h"

#include <QAction>
#include <QApplication>
#include <QKeySequence>
#include <QStringList>

#include <cstdio>

/*
 * MenuId / MenuRegistry / ActionBar 验收（工作台模式，不依赖业务模块）
 *   - MenuId 值域固定：menubar/<pageId>、view/title、viewContainer/title、view/item/context
 *   - MenuRegistry 静态登记菜单项：同 menu 同 id 先到者为准，按 owner 整批撤销
 *   - onDidChangeMenu 只在目标菜单变化时回调
 *   - ActionBar 是唯一 QAction 出口：文本/勾选/快捷键/数据/触发均生效，update 就地改，dispose 移除
 */
static int g_fail = 0;
#define OK(cond, msg)                                                                                                  \
    do                                                                                                                 \
    {                                                                                                                  \
        if (cond)                                                                                                      \
            std::printf("[ok] %s\n", msg);                                                                             \
        else                                                                                                           \
        {                                                                                                              \
            std::printf("[FAIL] %s (%s:%d)\n", msg, __FILE__, __LINE__);                                               \
            ++g_fail;                                                                                                  \
        }                                                                                                              \
    } while (0)

using nextpilot::plotscope::base::ActionBar;
using nextpilot::plotscope::base::IAction;
using nextpilot::plotscope::workbench::Action2;
using nextpilot::plotscope::workbench::IAction2Options;
using nextpilot::plotscope::workbench::IMenuItem;
using nextpilot::plotscope::workbench::MenuId;
using nextpilot::plotscope::workbench::MenuRegistry;
using nextpilot::plotscope::workbench::registerAction2;
using nextpilot::plotscope::workbench::RibbonActionMenuItem;
using nextpilot::plotscope::workbench::RibbonMenuItem;

int main(int argc, char **argv)
{
    QApplication app(argc, argv);

    // MenuId 值域
    OK(MenuId::menubar(QStringLiteral("plot")) == QStringLiteral("menubar/plot"), "menubar/<pageId> 形态");
    OK(MenuId::viewTitle() == QStringLiteral("view/title"), "view/title");
    OK(MenuId::viewContainerTitle() == QStringLiteral("viewContainer/title"), "viewContainer/title");
    OK(MenuId::viewItemContext() == QStringLiteral("view/item/context"), "view/item/context");

    // MenuRegistry：静态登记（appendMenuItem）+ 去重 + 卸载撤销 + 变更回调
    {
        MenuRegistry registry;
        const QString menu = MenuId::menubar(QStringLiteral("plot"));
        registry.appendMenuItem(menu,
                                RibbonMenuItem{QStringLiteral("ap.plot.pitch"), QStringLiteral("ribbon.group.plot"),
                                               QString(), QVariant(), 0, QStringLiteral("p1")});
        registry.appendMenuItem(menu,
                                RibbonMenuItem{QStringLiteral("ap.plot.roll"), QStringLiteral("ribbon.group.plot"),
                                               QString(), QVariant(), 1, QStringLiteral("p1")});
        registry.appendMenuItem(menu,
                                RibbonMenuItem{QStringLiteral("ap.plot.pitch"), QStringLiteral("ribbon.group.plot"),
                                               QString(), QVariant(), 2, QStringLiteral("p2")});
        OK(registry.getMenuItems(menu).size() == 2, "同 menu 同 id 只出第一条");
        OK(registry.getMenuItems(menu).at(0).command == QStringLiteral("ap.plot.pitch"), "先到者为准");

        int calls = 0;
        registry.onDidChangeMenu(menu, [&calls]() { ++calls; });
        registry.appendMenuItem(menu,
                                RibbonMenuItem{QStringLiteral("ap.data.open"), QStringLiteral("ribbon.group.data"),
                                               QString(), QVariant(), 3, QStringLiteral("p2")});
        OK(calls == 1, "目标 menu 变更触发回调");
        registry.appendMenuItem(MenuId::viewTitle(), RibbonMenuItem{QStringLiteral("x"), QString(), QString(),
                                                                    QVariant(), 0, QStringLiteral("p1")});
        OK(calls == 1, "非目标 menu 变更不触发");

        OK(registry.removeMenuItems(menu, QStringLiteral("p2")) == 1, "按 owner 撤销");
        OK(registry.getMenuItems(menu).size() == 2, "撤销后剩 p1 两条");

        // VSCode IMenuItem.group：同一菜单内的分组字段，原样登记。
        registry.appendMenuItem(menu, RibbonMenuItem{QStringLiteral("grp.plot"), QStringLiteral("ribbon.group.plot"),
                                                     QString(), QVariant(), 4, QStringLiteral("p1")});
        OK(registry.getMenuItems(menu).last().group == QStringLiteral("ribbon.group.plot"), "group 原样登记");
    }

    // 基准 IMenuItem 契约 vs Ribbon 扩展：基类名只承载基准字段，扩展自成派生类（用户裁定）。
    {
        RibbonMenuItem item(QStringLiteral("cmd.id"), QStringLiteral("nav"), QStringLiteral("cond"), QVariant(7), 3,
                            QStringLiteral("owner"), QStringLiteral("标题"), QStringLiteral("icon"),
                            QStringLiteral("action"), true, true, QStringLiteral("gallery"));
        item.alt = QStringLiteral("cmd.alt");
        item.isHiddenByDefault = true;
        const IMenuItem &asBase = item; // 向上转型：基类即基准契约面
        OK(asBase.command == QStringLiteral("cmd.id") && asBase.alt == QStringLiteral("cmd.alt") &&
               asBase.when == QStringLiteral("cond") && asBase.group == QStringLiteral("nav") && asBase.order == 3 &&
               asBase.isHiddenByDefault,
           "IMenuItem 基类字段=基准契约(command/alt/when/group/order/isHiddenByDefault)");
        OK(item.value.toInt() == 7 && item.owner == QStringLiteral("owner") && item.label == QStringLiteral("标题") &&
               item.icon == QStringLiteral("icon") && item.actionId == QStringLiteral("action") && item.checkable &&
               item.large && item.galleryGroup == QStringLiteral("gallery"),
           "RibbonMenuItem 派生字段=Ribbon 扩展(value/owner/label/icon/actionId/checkable/large/galleryGroup)");
    }

    // ActionBar：创建、字段生效、触发、就地更新、撤销
    {
        IAction item;
        item.id = QStringLiteral("ap.test");
        item.text = QStringLiteral("测试");
        item.checkable = true;
        item.shortcut = QStringLiteral("Ctrl+T");
        int fired = 0;
        item.trigger = [&fired]() { ++fired; };
        QAction *action = ActionBar::create(nullptr, item);
        OK(action != nullptr, "创建 QAction");
        OK(action->text() == QStringLiteral("测试"), "文本生效");
        OK(action->isCheckable(), "勾选态生效");
        OK(action->shortcut() == QKeySequence(QStringLiteral("Ctrl+T")), "快捷键生效");
        OK(action->data().toString() == QStringLiteral("ap.test"), "action id 生效");
        action->trigger();
        OK(fired == 1, "触发回调生效");

        item.text = QStringLiteral("改名");
        item.checkable = false;
        ActionBar::update(action, item);
        OK(action->text() == QStringLiteral("改名"), "就地更新文本");
        OK(!action->isCheckable(), "就地更新勾选态");
        ActionBar::dispose(action);
    }

    // registerAction2（对位 vs/platform/actions/common/actions.ts:821-874）：
    // 一个 descriptor 拆成命令 handler + 元数据 + 菜单项 + 键位规则四处登记；run 收到 accessor；
    // dispose 整批撤销。用基准语义跑一遍验证地基可用。
    {
        using namespace nextpilot::plotscope;
        commands::CommandsRegistry commands;
        MenuRegistry menus;
        commands::KeybindingsRegistry keybindings;

        int accessorSeen = 0;
        struct TestAction final : Action2
        {
            IAction2Options d;
            int *seen;
            const IAction2Options &descriptor() const override { return d; }
            foundation::Result<QVariant> run(const instantiation::ServicesAccessor &accessor,
                                             const QVariantMap &) override
            {
                if (accessor.get(instantiation::ServiceIdentifier<void>{"probe"}) == nullptr)
                    ++*seen; // accessor 可用（lookup 缺省返回空，但对象本身的 get 可调）
                return foundation::Result<QVariant>{QVariant(42)};
            }
        } action;
        action.d.id = QStringLiteral("test.action2");
        action.d.title = QStringLiteral("测试动作2");
        action.d.category = QStringLiteral("测试");
        action.d.icon = QStringLiteral("gear");
        action.d.shortcut = QStringLiteral("Ctrl+2");
        action.seen = &accessorSeen;
        RibbonActionMenuItem mi;
        mi.menuId = MenuId::menubar(QStringLiteral("test"));
        mi.group = QStringLiteral("group.a");
        action.d.menu.append(mi);

        base::IDisposable *reg = registerAction2(&action, commands, menus, keybindings);
        OK(reg != nullptr, "registerAction2 返回 disposable");
        OK(commands.hasHandler(QStringLiteral("test.action2")), "Action2 注册命令 handler");
        OK(commands.getCommandMetadata(QStringLiteral("test.action2")) != nullptr, "Action2 注册命令元数据");
        OK(menus.getMenuItems(mi.menuId).size() == 1, "Action2 登记菜单项");
        OK(menus.getMenuItems(mi.menuId).first().command == QStringLiteral("test.action2"), "菜单项指向命令 id");
        OK(keybindings.sequenceFor(QStringLiteral("test.action2")) == QStringLiteral("Ctrl+2"),
           "Action2 注册键位规则（对位 registerKeybindingRule）");

        foundation::Result<QVariant> out{QVariant()};
        OK(commands.executeById(QStringLiteral("test.action2"), {}, &out, nullptr) && out.value().toInt() == 42,
           "Action2 命令可执行且 run 结果回传");
        OK(accessorSeen == 1, "Action2 run 收到可用 accessor");

        // 重名保护（对位基准 if (getCommand(id)) throw）：同 id 再注册应被拒。
        OK(registerAction2(&action, commands, menus, keybindings) == nullptr, "重复 id 注册被拒（重名保护）");

        reg->dispose();
        OK(!commands.hasHandler(QStringLiteral("test.action2")), "dispose 撤销命令 handler");
        OK(commands.getCommandMetadata(QStringLiteral("test.action2")) == nullptr, "dispose 撤销元数据");
        OK(menus.getMenuItems(mi.menuId).isEmpty(), "dispose 撤销菜单项");
        OK(keybindings.sequenceFor(QStringLiteral("test.action2")).isEmpty(), "dispose 撤销键位规则");
        delete reg;
    }

    std::printf(g_fail == 0 ? "全部通过\n" : "失败 %d 项\n", g_fail);
    return g_fail == 0 ? 0 : 1;
}
