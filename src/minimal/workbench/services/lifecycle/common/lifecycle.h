#pragma once

namespace nextpilot::plotscope::workbench {

// 对位 VSCode `LifecyclePhase`：贡献按阶段初始化，数值即顺序。
enum class LifecyclePhase
{
    Starting = 1,  // 服务已就绪，工作台部件未建
    Ready = 2,     // 部件已建，可挂 UI
    Restored = 3,  // 工作区/窗口状态已恢复
    Eventually = 4 // 启动收尾，可做低优先级工作
};

// 对位 VSCode `WorkbenchPhase`（contributions.ts:31-62）：贡献实例化时机。
// 基准 `BlockStartup = LifecyclePhase.Starting` 等四值与 LifecyclePhase 一一对应，
// 它是 registerWorkbenchContribution2 第三参的公开类型；本仓工作台按 LifecyclePhase
// 驱动 instantiate，两者数值一致，注册面用 WorkbenchPhase 表达基准语义。
enum class WorkbenchPhase
{
    BlockStartup = static_cast<int>(LifecyclePhase::Starting),
    BlockRestore = static_cast<int>(LifecyclePhase::Ready),
    AfterRestored = static_cast<int>(LifecyclePhase::Restored),
    Eventually = static_cast<int>(LifecyclePhase::Eventually)
};

// WorkbenchPhase → LifecyclePhase：注册面按基准命名，实例化按 lifecycle 阶段驱动。
constexpr LifecyclePhase toLifecyclePhase(WorkbenchPhase phase)
{
    return static_cast<LifecyclePhase>(static_cast<int>(phase));
}

} // namespace nextpilot::plotscope::workbench
