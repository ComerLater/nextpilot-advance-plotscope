#include "workbench.common.main.h"

#include "workbench/common/include/WorkbenchServiceIds.h"
#include "workbench/common/include/IStatusbarService.h"

namespace nextpilot::plotscope::workbench {

using nextpilot::plotscope::instantiation::ServiceTypeTag;

// 集中登记全部壳服务（对位 VSCode workbench.common.main.ts 的 registerSingleton 清单）。
// 实例由组合根持有，这里只把借用裸指针登记进根容器。
void registerWorkbenchServices(
    instantiation::InstantiationService &services, environment::IEnvironmentService &environment,
    storage::IStorageService &storage, workspace::IWorkspaceContextService &workspace,
    notification::INotificationService &notification, dialogs::IDialogService &dialogs,
    telemetry::ITelemetryService &telemetry, nextpilot::plotscope::configuration::ConfigurationService &configuration,
    commands::ICommandService &commands, MenuRegistry &menus, ViewRegistry &views, IStatusbarService &statusbarRead,
    nextpilot::plotscope::statusbar::StatusbarService &statusbarSpecs, nextpilot::plotscope::log::LogService &log,
    WorkbenchThemeService &theme, settings::ConfigurationService &configSpecs, IExtensionService &extensions,
    IWorkbenchContributionsRegistry &contributions)
{
    // 依赖逆序注册（platform 面先登记，workbench 侧服务后登记），保证 accessor 取用与诊断输出不变。
    services.registerSingleton(kEnvironmentServiceId.name(), &environment, QStringLiteral("platform"), 1,
                               ServiceTypeTag<environment::IEnvironmentService>::value());
    services.registerSingleton(kStorageServiceId.name(), &storage, QStringLiteral("platform"), 1,
                               ServiceTypeTag<storage::IStorageService>::value());

    services.registerSingleton(QStringLiteral("vscode.configuration"), &configuration, QStringLiteral("workbench"), 1,
                               ServiceTypeTag<nextpilot::plotscope::configuration::ConfigurationService>::value());
    services.registerSingleton(QStringLiteral("vscode.statusbar"), &statusbarRead, QStringLiteral("workbench"), 1,
                               ServiceTypeTag<nextpilot::plotscope::workbench::IStatusbarService>::value());
    services.registerSingleton(QStringLiteral("vscode.log"), &log, QStringLiteral("workbench"), 1,
                               ServiceTypeTag<nextpilot::plotscope::log::LogService>::value());
    services.registerSingleton(QStringLiteral("views.registry"), &views, QStringLiteral("core.workbench.shell"), 1,
                               ServiceTypeTag<ViewRegistry>::value());
    services.registerSingleton(kMenuRegistryServiceId.name(), &menus, QStringLiteral("core.workbench.shell"), 1,
                               ServiceTypeTag<MenuRegistry>::value());
    services.registerSingleton(kStatusbarSpecServiceId.name(), &statusbarSpecs, QStringLiteral("workbench"), 1,
                               ServiceTypeTag<nextpilot::plotscope::statusbar::StatusbarService>::value());
    services.registerSingleton(kThemeManagerServiceId.name(), &theme, QStringLiteral("workbench"), 1,
                               ServiceTypeTag<WorkbenchThemeService>::value());
    services.registerSingleton(kConfigSpecServiceId.name(), &configSpecs, QStringLiteral("core.settings"), 1,
                               ServiceTypeTag<settings::ConfigurationService>::value());
    services.registerSingleton(QStringLiteral("vscode.commands"), &commands, QStringLiteral("workbench"), 1,
                               ServiceTypeTag<nextpilot::plotscope::commands::ICommandService>::value());

    // platform 服务面（组合根持有实例，容器只存借用裸指针）。
    services.registerSingleton(kWorkspaceServiceId.name(), &workspace, QStringLiteral("platform"), 1,
                               ServiceTypeTag<workspace::IWorkspaceContextService>::value());
    services.registerSingleton(kNotificationServiceId.name(), &notification, QStringLiteral("platform"), 1,
                               ServiceTypeTag<notification::INotificationService>::value());
    services.registerSingleton(kDialogServiceId.name(), &dialogs, QStringLiteral("platform"), 1,
                               ServiceTypeTag<dialogs::IDialogService>::value());
    services.registerSingleton(kTelemetryServiceId.name(), &telemetry, QStringLiteral("platform"), 1,
                               ServiceTypeTag<telemetry::ITelemetryService>::value());

    services.registerSingleton(QStringLiteral("vscode.extensions"), &extensions, QStringLiteral("workbench"), 1,
                               ServiceTypeTag<IExtensionService>::value());
    services.registerSingleton(kWorkbenchContributionsRegistryId.name(), &contributions,
                               QStringLiteral("core.workbench.shell"), 1,
                               ServiceTypeTag<IWorkbenchContributionsRegistry>::value());
}

} // namespace nextpilot::plotscope::workbench
