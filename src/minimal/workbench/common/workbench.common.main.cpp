#include "workbench.common.main.h"

#include "workbench/browser/workbench/Workbench.h"
#include "workbench/common/include/WorkbenchServiceIds.h"
#include "workbench/common/include/IStatusbarService.h"
#include "workbench/services/themes/browser/WorkbenchThemeService.h"
#include "workbench/services/statusbar/browser/StatusbarService.h"
#include "workbench/common/contributions/IWorkbenchContributionsRegistry.h"
#include "workbench/common/contributions/WorkbenchContributionsRegistry.h"
#include "workbench/common/views/ViewRegistry.h"
#include "workbench/services/extensions/browser/ExtensionService.h"
#include "workbench/contrib/settings/browser/ConfigurationService.h"
#include "platform/commands/common/CommandService.h"
#include "platform/commands/common/ICommandService.h"
#include "platform/actions/common/MenuRegistry.h"
#include "platform/theme/common/IThemeService.h"
#include "platform/environment/include/environment/EnvironmentService.h"
#include "platform/workspace/include/workspace/WorkspaceService.h"
#include "platform/storage/include/storage/StorageService.h"
#include "platform/notification/include/notification/NotificationService.h"
#include "platform/dialogs/include/dialogs/DialogService.h"
#include "platform/telemetry/include/telemetry/NullTelemetryService.h"
#include "platform/instantiation/include/InstantiationService.h"
#include "platform/configuration/common/ConfigurationService.h"
#include "platform/log/common/LogService.h"

namespace nextpilot::plotscope::workbench {

using nextpilot::plotscope::instantiation::ServiceTypeTag;

// 集中登记全部壳服务（对位 VSCode workbench.common.main.ts 的 registerSingleton 清单）。
// Workbench 构造期已经建好各服务实例，这里只把借用裸指针登记进根容器。
void registerWorkbenchServices(instantiation::InstantiationService &services, Workbench &workbench)
{
    // 依赖逆序注册（environments/storage 先登记，Workbench 侧服务后登记），
    // 与 WorkbenchStarter 原顺序一致，保证 accessor 取用与诊断输出不变。
    services.registerSingleton(
        kEnvironmentServiceId.name(), static_cast<environment::IEnvironmentService *>(workbench.environmentService()),
        QStringLiteral("platform"), 1, ServiceTypeTag<environment::IEnvironmentService>::value());
    services.registerSingleton(kStorageServiceId.name(),
                               static_cast<storage::IStorageService *>(workbench.storageService()),
                               QStringLiteral("platform"), 1, ServiceTypeTag<storage::IStorageService>::value());

    auto *window = static_cast<Workbench *>(&workbench);
    services.registerSingleton(QStringLiteral("vscode.configuration"), &window->configuration(),
                               QStringLiteral("workbench"), 1,
                               ServiceTypeTag<nextpilot::plotscope::configuration::ConfigurationService>::value());
    services.registerSingleton(
        QStringLiteral("vscode.statusbar"),
        static_cast<nextpilot::plotscope::workbench::IStatusbarService *>(&window->statusbarService()),
        QStringLiteral("workbench"), 1, ServiceTypeTag<nextpilot::plotscope::workbench::IStatusbarService>::value());
    services.registerSingleton(QStringLiteral("vscode.log"), &window->log(), QStringLiteral("workbench"), 1,
                               ServiceTypeTag<nextpilot::plotscope::log::LogService>::value());
    services.registerSingleton(QStringLiteral("views.registry"),
                               static_cast<ViewRegistry *>(workbench.ownedViewRegistry()),
                               QStringLiteral("core.workbench.shell"), 1, ServiceTypeTag<ViewRegistry>::value());
    services.registerSingleton(kMenuRegistryServiceId.name(), workbench.ownedMenuRegistry(),
                               QStringLiteral("core.workbench.shell"), 1, ServiceTypeTag<MenuRegistry>::value());
    services.registerSingleton(kStatusbarSpecServiceId.name(), &window->statusbarService(), QStringLiteral("workbench"),
                               1, ServiceTypeTag<nextpilot::plotscope::statusbar::StatusbarService>::value());
    services.registerSingleton(kThemeManagerServiceId.name(), window->themeManager(), QStringLiteral("workbench"), 1,
                               ServiceTypeTag<WorkbenchThemeService>::value());
    services.registerSingleton(kConfigSpecServiceId.name(), workbench.minimalConfiguration().get(),
                               QStringLiteral("core.settings"), 1,
                               ServiceTypeTag<settings::ConfigurationService>::value());
    services.registerSingleton(
        QStringLiteral("vscode.commands"),
        static_cast<nextpilot::plotscope::commands::ICommandService *>(workbench.ownedCommandService()),
        QStringLiteral("workbench"), 1, ServiceTypeTag<nextpilot::plotscope::commands::ICommandService>::value());

    // A0-M7h：platform 服务面。组合根持有实例，容器只存借用裸指针。
    services.registerSingleton(
        kWorkspaceServiceId.name(), static_cast<workspace::IWorkspaceContextService *>(workbench.workspaceService()),
        QStringLiteral("platform"), 1, ServiceTypeTag<workspace::IWorkspaceContextService>::value());
    services.registerSingleton(kNotificationServiceId.name(),
                               static_cast<notification::INotificationService *>(workbench.notificationService()),
                               QStringLiteral("platform"), 1,
                               ServiceTypeTag<notification::INotificationService>::value());
    services.registerSingleton(kDialogServiceId.name(),
                               static_cast<dialogs::IDialogService *>(workbench.dialogService()),
                               QStringLiteral("platform"), 1, ServiceTypeTag<dialogs::IDialogService>::value());
    services.registerSingleton(kTelemetryServiceId.name(),
                               static_cast<telemetry::ITelemetryService *>(workbench.telemetryService()),
                               QStringLiteral("platform"), 1, ServiceTypeTag<telemetry::ITelemetryService>::value());

    services.registerSingleton(
        QStringLiteral("vscode.extensions"),
        static_cast<nextpilot::plotscope::workbench::IExtensionService *>(workbench.ownedExtensionService()),
        QStringLiteral("workbench"), 1, ServiceTypeTag<nextpilot::plotscope::workbench::IExtensionService>::value());
    services.registerSingleton(
        kWorkbenchContributionsRegistryId.name(),
        static_cast<nextpilot::plotscope::workbench::IWorkbenchContributionsRegistry *>(workbench.ownedContributions()),
        QStringLiteral("core.workbench.shell"), 1,
        ServiceTypeTag<nextpilot::plotscope::workbench::IWorkbenchContributionsRegistry>::value());
}

} // namespace nextpilot::plotscope::workbench
