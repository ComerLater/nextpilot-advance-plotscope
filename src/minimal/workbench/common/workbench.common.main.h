#pragma once

// 对位 VSCode `src/vs/workbench/workbench.common.main.ts`：集中 registerSingleton 全部壳服务。
// 只提供模块级函数，无类、无全局实例；实例所有权归 Workbench 组合根宿主，
// 本函数只把借用裸指针登记进根容器（本仓 InstantiationService 不拥有实例）。

#include <QString>

namespace nextpilot::plotscope::instantiation {
class InstantiationService;
}
namespace nextpilot::plotscope::workbench {
class Workbench;
}

namespace nextpilot::plotscope::workbench {

// 把 Workbench 持有的全部壳服务登记进根容器。对位 VSCode 的集中注册清单：
// 新增壳服务只在这里加一行 registerSingleton，不改组合根编排。
// 同一 id 二次注册会被容器拒绝并记诊断（原有语义）。
void registerWorkbenchServices(instantiation::InstantiationService &services, Workbench &workbench);

} // namespace nextpilot::plotscope::workbench
