#pragma once

// 工作台内置视图的**声明半 + 注册半**：声明由 Workbench 组合根作为内置扩展
// `core.workbench` 登记，经 ExtensionService 统一 binder 挂进 views.registry；
// 工厂实现留在各自模块目录，工作台不反向 include 装配层。

#include "workbench/common/contributions.h"

namespace nextpilot::plotscope::instantiation {
class InstantiationService;
}

namespace nextpilot::plotscope::workbench {

// 注册 core.workbench 的 view provider。幂等：registerViewProvider 先到者为准。
// services 无 views.registry（未装配）时返回 false，不硬造。
bool registerWorkbenchViews(instantiation::InstantiationService *services);
// 声明半：panel 容器与 output 视图；provider 由 registerWorkbenchViews 装。
// 问题/诊断视图（workbench.panel.markers）归 VSCode 内置 contrib（script gui）声明。
ContributesDoc builtinWorkbenchViewContributes();

} // namespace nextpilot::plotscope::workbench
