#pragma once

// 对位 VSCode src/vs/workbench/browser/parts/auxiliarybar/auxiliaryBarActions.ts。
// 辅助栏（本仓 auxZone）显隐动作按基准文件归位，Action2 风格，经 IWorkbenchLayoutService
// 访问 AuxiliaryBar 显隐（本仓该 Part 的宿主在 PanelPart，动作归属仍照基准独立成文件）。

#include "platform/actions/common/actions.h"

namespace nextpilot::plotscope::workbench {

// 对位 auxiliaryBarActions.ts ToggleAuxiliaryBarAction（id workbench.action.toggleAuxiliaryBar）。
class ToggleAuxiliaryBarAction final : public IAction2
{
public:
    const Action2Descriptor &descriptor() const override;
    foundation::Result<QVariant> run(const instantiation::ServicesAccessor &accessor, const QVariantMap &args) override;

private:
    mutable Action2Descriptor m_desc;
};

// 注册本文件所有 Action2（对位 auxiliaryBarActions.ts 末尾的 registerAction2 调用）。
void registerAuxiliaryBarActions(commands::CommandsRegistry &commands, MenuRegistry &menus,
                                 commands::KeybindingsRegistry &keybindings);

} // namespace nextpilot::plotscope::workbench
