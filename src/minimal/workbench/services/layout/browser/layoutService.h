#pragma once

// 对位 VSCode src/vs/workbench/services/layout/browser/layoutService.ts。
//
// VSCode 的 action（layoutActions.ts）不直接持有 Part，而是经
// `accessor.get(IWorkbenchLayoutService).isVisible(Parts.X) / setPartHidden(...)` 访问
// 各区域可见性。本仓提供同形态接口，由 Workbench 实现并注册为服务——action.run
// 经 ServicesAccessor 取它，即可内聚原本散在 Workbench::runShellAction 的 UI 动作。
//
// 裁剪口径（AGENTS.md）：只暴露基准确有、且本仓 action 实际需要的 isVisible/setPartHidden；
// Parts 枚举值照抄基准字符串常量。saveState/restoreState 等本仓布局持久化不是基准
// 方法，不进本接口（仍由 Workbench 自己持有）。
//
// 服务 id：对位 VSCode `ILayoutService = createDecorator('layoutService')`
// （IWorkbenchLayoutService 由 refineServiceDecorator 复用同一 id）。

#include "platform/instantiation/common/instantiation.h"

#include <QString>

namespace nextpilot::plotscope::workbench {

// 对位 VSCode `export enum Parts`（layoutService.ts:24-33）；只列本仓 action 需要的面。
enum class LayoutPart
{
    Activitybar,
    Sidebar,
    Panel,
    AuxiliaryBar,
    Editor,
    Statusbar,
};

// 对位 VSCode `IWorkbenchLayoutService` 的可见性面（layoutService.ts:601,608）。
class IWorkbenchLayoutService
{
public:
    virtual ~IWorkbenchLayoutService() = default;

    // 对位 `isVisible(part)`：区域当前是否可见。
    virtual bool isVisible(LayoutPart part) const = 0;
    // 对位 `setPartHidden(hidden, part)`：设置区域隐藏态，返回是否发生变化。
    virtual bool setPartHidden(bool hidden, LayoutPart part) = 0;
    // 对位 `togglePart`（layoutActions 用 isVisible+setPartHidden 组合实现）：
    // 便捷切换，返回切换后是否可见。
    virtual bool togglePart(LayoutPart part) = 0;
};

namespace Extensions {
constexpr ::nextpilot::plotscope::instantiation::ServiceIdentifier<
    ::nextpilot::plotscope::workbench::IWorkbenchLayoutService>
    LayoutService{"layoutService"};
} // namespace Extensions

} // namespace nextpilot::plotscope::workbench
