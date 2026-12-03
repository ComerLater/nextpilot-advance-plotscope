#include "workbench/browser/parts/panel/panelActions.h"

#include "workbench/services/layout/browser/layoutService.h"

namespace nextpilot::plotscope::workbench {

const Action2Descriptor &TogglePanelAction::descriptor() const
{
    if (m_desc.id.isEmpty())
    {
        // 对位 panelActions.ts TogglePanelAction 的 descriptor：
        //   id / title / category.View / f1 / keybinding CtrlCmd+J / menu。
        m_desc.id = QStringLiteral("workbench.action.togglePanel");
        m_desc.title = QStringLiteral("Toggle Panel Visibility");
        m_desc.category = QStringLiteral("View");
        m_desc.shortcut = QStringLiteral("Ctrl+J");
        m_desc.when = QStringLiteral("!inLayoutMode");
        m_desc.f1 = true;

        // VSCode 菜单挂 MenubarAppearanceMenu / LayoutControlMenuSubmenu（本仓无此 MenuId）。
        // 本仓对位落点：视图页（ribbon.page.view）——Ribbon 由 SARibbon 承载（AGENTS 豁免）。
        Action2MenuItem mi;
        mi.menuId = MenuId::menubar(QStringLiteral("ribbon.page.view"));
        mi.group = QStringLiteral("ribbon.group.view.panels");
        mi.label = QStringLiteral("显示/隐藏底部面板");
        mi.icon = QStringLiteral("panel");
        mi.order = 1;
        m_desc.menu.append(mi);
    }
    return m_desc;
}

foundation::Result<QVariant> TogglePanelAction::run(const instantiation::ServicesAccessor &accessor,
                                                    const QVariantMap &)
{
    // 对位 panelActions.ts：accessor.get(IWorkbenchLayoutService) → isVisible → setPartHidden。
    // 本仓"空壳首次 Ctrl+J 先建 Output"逻辑在 IWorkbenchLayoutService::setPartHidden(Panel)
    // 内承载，action 层保持基准语义（不掺本仓特例）。
    auto *layout = accessor.get(Extensions::LayoutService);
    if (!layout)
        return foundation::fail(QStringLiteral("E_NO_LAYOUT_SERVICE"), QStringLiteral("布局服务不可用"));
    const bool visible = layout->isVisible(LayoutPart::Panel);
    layout->setPartHidden(visible, LayoutPart::Panel);
    return foundation::Result<QVariant>{QVariant(!visible)};
}

void registerPanelActions(commands::CommandsRegistry &commands, MenuRegistry &menus,
                          commands::KeybindingsRegistry &keybindings)
{
    static TogglePanelAction action;
    (void)registerAction2(&action, commands, menus, keybindings);
}

} // namespace nextpilot::plotscope::workbench
