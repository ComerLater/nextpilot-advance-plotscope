#pragma once

// 对位 VSCode src/vs/workbench/browser/parts/panel/panelActions.ts。
// 面板显隐动作按基准文件归位，用 Action2 descriptor 一处声明命令/元数据/菜单，
// run(accessor) 经 IWorkbenchLayoutService 访问 Panel 显隐（不直接持有 QWidget）。

#include "platform/actions/common/actions.h"

namespace nextpilot::plotscope::workbench {

// 对位 panelActions.ts TogglePanelAction（id workbench.action.togglePanel）。
class TogglePanelAction final : public IAction2
{
public:
    const Action2Descriptor &descriptor() const override;
    foundation::Result<QVariant> run(const instantiation::ServicesAccessor &accessor, const QVariantMap &args) override;

private:
    mutable Action2Descriptor m_desc;
};

// 注册本文件所有 Action2（对位 panelActions.ts 末尾的 registerAction2 调用）。
void registerPanelActions(commands::CommandsRegistry &commands, MenuRegistry &menus,
                          commands::KeybindingsRegistry &keybindings);

} // namespace nextpilot::plotscope::workbench
