#pragma once

// 对位 VSCode `src/vs/workbench/workbench.common.main.ts`：集中 registerSingleton 全部壳服务。
// 只提供模块级函数，无类、无全局实例。
//
// 与基准的差异：基准的 `serviceCollection.set(id, descriptor)` 由容器按 descriptor 延迟创建
// 并负责 dispose；本仓 `InstantiationService::registerSingleton` 只存借用裸指针，实例由组合根
// 持有。故本函数据此收各服务引用，不依赖 Workbench 类型。

#include "platform/commands/common/ICommandService.h"
#include "platform/configuration/common/ConfigurationService.h"
#include "platform/environment/include/environment/IEnvironmentService.h"
#include "platform/storage/include/storage/IStorageService.h"
#include "platform/workspace/include/workspace/IWorkspaceContextService.h"
#include "platform/notification/include/notification/INotificationService.h"
#include "platform/dialogs/include/dialogs/IDialogService.h"
#include "platform/telemetry/include/telemetry/ITelemetryService.h"
#include "platform/log/common/LogService.h"
#include "platform/actions/common/MenuRegistry.h"
#include "platform/instantiation/include/InstantiationService.h"
#include "workbench/common/views/ViewRegistry.h"
#include "workbench/common/contributions/IWorkbenchContributionsRegistry.h"
#include "workbench/services/extensions/common/IExtensionService.h"
#include "workbench/services/statusbar/browser/StatusbarService.h"
#include "workbench/contrib/settings/browser/ConfigurationService.h"

namespace nextpilot::plotscope::workbench {

class IStatusbarService;
class WorkbenchThemeService;

// 把组合根持有的全部壳服务登记进根容器。对位基准的集中注册清单：
// 新增壳服务只在这里加一行 registerSingleton，不改组合根编排。
// 同一 id 二次注册会被容器拒绝并记诊断（原有语义）。
void registerWorkbenchServices(
    instantiation::InstantiationService &services, environment::IEnvironmentService &environment,
    storage::IStorageService &storage, workspace::IWorkspaceContextService &workspace,
    notification::INotificationService &notification, dialogs::IDialogService &dialogs,
    telemetry::ITelemetryService &telemetry, nextpilot::plotscope::configuration::ConfigurationService &configuration,
    commands::ICommandService &commands, MenuRegistry &menus, ViewRegistry &views, IStatusbarService &statusbarRead,
    nextpilot::plotscope::statusbar::StatusbarService &statusbarSpecs, nextpilot::plotscope::log::LogService &log,
    WorkbenchThemeService &theme, settings::ConfigurationService &configSpecs, IExtensionService &extensions,
    IWorkbenchContributionsRegistry &contributions);

} // namespace nextpilot::plotscope::workbench
