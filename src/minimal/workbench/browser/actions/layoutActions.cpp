#include "workbench/browser/actions/layoutActions.h"

#include "workbench/services/layout/browser/layoutService.h"

namespace nextpilot::plotscope::workbench {

const Action2Descriptor &ToggleSidebarVisibilityAction::descriptor() const
{
    if (m_desc.id.isEmpty())
    {
        // 对位 layoutActions.ts:344-394 的 descriptor：
        //   id / title / category.View / f1 / keybinding CtrlCmd+B / menu。
        m_desc.id = QStringLiteral("workbench.action.toggleSidebarVisibility");
        m_desc.title = QStringLiteral("Toggle Primary Side Bar Visibility");
        m_desc.category = QStringLiteral("View");
        m_desc.shortcut = QStringLiteral("Ctrl+B");
        m_desc.when = QStringLiteral("!inLayoutMode"); // precondition: LayoutModeContext.negate()
        m_desc.f1 = true;

        // VSCode 菜单挂 LayoutControlMenuSubmenu / MenubarAppearanceMenu（本仓无此 MenuId）。
        // 本仓对位落点：视图页（ribbon.page.view）——Ribbon 由 SARibbon 承载（AGENTS 豁免）。
        Action2MenuItem mi;
        mi.menuId = MenuId::menubar(QStringLiteral("ribbon.page.view"));
        mi.group = QStringLiteral("ribbon.group.view.panels");
        mi.label = QStringLiteral("显示/隐藏左栏");
        mi.icon = QStringLiteral("view_panel");
        mi.order = 0;
        m_desc.menu.append(mi);
    }
    return m_desc;
}

foundation::Result<QVariant> ToggleSidebarVisibilityAction::run(const instantiation::ServicesAccessor &accessor,
                                                                const QVariantMap &)
{
    // 对位 layoutActions.ts:382-394：accessor.get(IWorkbenchLayoutService) → isVisible →
    // setPartHidden。本仓无 screen-reader alert，statusbar 提示由 runShellAction 兼容路径保留。
    auto *layout = accessor.get(Extensions::LayoutService);
    if (!layout)
        return foundation::fail(QStringLiteral("E_NO_LAYOUT_SERVICE"), QStringLiteral("布局服务不可用"));
    const bool visible = layout->isVisible(LayoutPart::Sidebar);
    layout->setPartHidden(visible, LayoutPart::Sidebar);
    return foundation::Result<QVariant>{QVariant(!visible)};
}

void registerLayoutActions(commands::CommandsRegistry &commands, MenuRegistry &menus,
                           commands::KeybindingsRegistry &keybindings)
{
    // VSCode 末尾：registerAction2(ToggleSidebarVisibilityAction)。
    static ToggleSidebarVisibilityAction action;
    (void)registerAction2(&action, commands, menus, keybindings);
}

} // namespace nextpilot::plotscope::workbench
