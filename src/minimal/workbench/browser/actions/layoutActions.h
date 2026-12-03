#pragma once

// 对位 VSCode src/vs/workbench/browser/actions/layoutActions.ts。
// 本仓 shell 布局动作按基准文件归位，用 Action2 descriptor 一处声明命令/元数据/菜单，
// run(accessor) 经 IWorkbenchLayoutService 访问各 Part 显隐（不直接持有 QWidget）。
//
// 第2轮先迁移 ToggleSidebarVisibilityAction（对位 layoutActions.ts:343）。其余布局动作
// （Panel/AuxiliaryBar/Statusbar）在后续轮次按同模式迁移。

#include "platform/actions/common/actions.h"

namespace nextpilot::plotscope::workbench {

// 对位 layoutActions.ts:343 ToggleSidebarVisibilityAction。
class ToggleSidebarVisibilityAction final : public IAction2
{
public:
    const Action2Descriptor &descriptor() const override;
    foundation::Result<QVariant> run(const instantiation::ServicesAccessor &accessor, const QVariantMap &args) override;

private:
    mutable Action2Descriptor m_desc; // 首次 descriptor() 惰性填充（含菜单位置）
};

// 注册本文件所有 Action2（对位 layoutActions.ts 末尾的 registerAction2 调用）。
void registerLayoutActions(commands::CommandsRegistry &commands, MenuRegistry &menus,
                           commands::KeybindingsRegistry &keybindings);

} // namespace nextpilot::plotscope::workbench
