#pragma once

// 对位 VSCode `src/vs/workbench/workbench.common.main.ts`：集中 `registerSingleton` 全部壳服务。
// 只登记 descriptor，不建实例；实例化在 `Workbench.startup()` → `initServices()`。

#include <QString>

#include <memory>

namespace nextpilot::plotscope::instantiation {
class InstantiationService;
class ServiceCollection;
}

namespace nextpilot::plotscope::workbench {

// 把壳服务的 descriptor 登记进 `instantiation::getSingletonServiceDescriptors()`。
// 新增壳服务只在这里加一行，不改组合根编排。
void registerWorkbenchServices();

// 标准内置装配清单（对位 VSCode workbench.common.main.ts 的集中 import）：
// shell / builtinViews 声明登记；由 Workbench::startup() 调用。
void registerStandardBuiltinExtensions(class Workbench &workbench);

// Headless 服务装配（供 CLI --script 等无窗口入口复用，与 GUI startup 同源）：
// 建局部 ServiceCollection + InstantiationService，只登记纯 Core service
// （CommandService / Log / Environment / Workspace），不碰进程级 descriptor 表、
// 不引入 GUI 符号。调用方随后对 workbenchContributionsRegistry() 按
// LifecyclePhase::Starting instantiate，即可让注册在 Starting 阶段的业务 command
// （data.*/script.*/plot.*）就位。GUI service（Editor/Debug/Statusbar/Theme）留空，
// contribution 构造时按既有 nullptr 防御降级（如 registerStatusbar 早退）。
struct HeadlessServices
{
    std::shared_ptr<instantiation::ServiceCollection> collection;
    std::unique_ptr<instantiation::InstantiationService> root;
};
HeadlessServices initHeadlessServices(const QString &extensionsDir = QString(),
                                      const QString &workspaceFolder = QString());

} // namespace nextpilot::plotscope::workbench
