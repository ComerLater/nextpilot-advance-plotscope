#include "workbench/browser/parts/auxiliarybar/auxiliaryBarActions.h"

#include "workbench/services/layout/browser/layoutService.h"

namespace nextpilot::plotscope::workbench {

const Action2Descriptor &ToggleAuxiliaryBarAction::descriptor() const
{
    if (m_desc.id.isEmpty())
    {
        // 对位 auxiliaryBarActions.ts ToggleAuxiliaryBarAction 的 descriptor：
        //   id / title / category.View / f1 / keybinding CtrlCmd+Alt+B / menu。
        m_desc.id = QStringLiteral("workbench.action.toggleAuxiliaryBar");
        m_desc.title = QStringLiteral("Toggle Secondary Side Bar Visibility");
        m_desc.category = QStringLiteral("View");
        m_desc.shortcut = QStringLiteral("Ctrl+Alt+B");
        m_desc.when = QStringLiteral("!inLayoutMode");
        m_desc.f1 = true;

        Action2MenuItem mi;
        mi.menuId = MenuId::menubar(QStringLiteral("ribbon.page.view"));
        mi.group = QStringLiteral("ribbon.group.view.panels");
        mi.label = QStringLiteral("显示/隐藏辅助栏");
        mi.icon = QStringLiteral("layoutSidebarRight");
        mi.order = 2;
        m_desc.menu.append(mi);
    }
    return m_desc;
}

foundation::Result<QVariant> ToggleAuxiliaryBarAction::run(const instantiation::ServicesAccessor &accessor,
                                                           const QVariantMap &)
{
    // 对位 auxiliaryBarActions.ts：accessor.get(IWorkbenchLayoutService) → toggleSecondarySideBar。
    auto *layout = accessor.get(Extensions::LayoutService);
    if (!layout)
        return foundation::fail(QStringLiteral("E_NO_LAYOUT_SERVICE"), QStringLiteral("布局服务不可用"));
    const bool visible = layout->isVisible(LayoutPart::AuxiliaryBar);
    layout->setPartHidden(visible, LayoutPart::AuxiliaryBar);
    return foundation::Result<QVariant>{QVariant(!visible)};
}

void registerAuxiliaryBarActions(commands::CommandsRegistry &commands, MenuRegistry &menus,
                                 commands::KeybindingsRegistry &keybindings)
{
    static ToggleAuxiliaryBarAction action;
    (void)registerAction2(&action, commands, menus, keybindings);
}

} // namespace nextpilot::plotscope::workbench
