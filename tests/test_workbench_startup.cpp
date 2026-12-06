// Workbench::startup 最小验收：组合根在 minimal 内，入口不再手工装配。
// 只链 minimal 目标，不碰任何 product/contrib 业务。

#include "platform/dialogs/common/dialogs.h"
#include "platform/environment/common/environment.h"
#include "platform/notification/common/notification.h"
#include "platform/telemetry/common/telemetry.h"
#include "platform/workspace/common/workspace.h"
#include "workbench.h"
#include "workbench/browser/layout.h"
#include "product.h"
#include "platform/instantiation/common/instantiationService.h"
#include "workbench/services/statusbar/browser/statusbar.h"
#include "workbench/services/editor/browser/editorResolverService.h"
#include "workbench/services/views/common/viewsService.h"
#include "workbench/services/extensions/common/extensions.h"
#include "workbench/common/views.h"
#include "workbench/services/extensions/common/extensionDescriptionRegistry.h"
#include "platform/configuration/common/configuration.h"
#include "platform/actions/common/actions.h"

#include <QApplication>
#include <QPointer>

#include <cstdio>
#include <cstdlib>
#include <type_traits>

// 回归守卫：ADS 在 restoreState()/布局重建时 deleteLater() 整棵 area 树。
// lastArea() 缓存若用裸指针会悬垂，打开新 sidebar 视图时 qobject_cast 崩溃。
// 这里编译期锁定缓存值类型必须是 QPointer，防止有人改回裸指针。
static_assert(
    std::is_same<nextpilot::plotscope::workbench::Layout::AreaMap::value_type, QPointer<ads::CDockAreaWidget>>::value,
    "Layout::AreaMap must cache QPointer<CDockAreaWidget> to survive ADS layout rebuild");

#define CHECK(cond)                                                                                                    \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(cond))                                                                                                   \
        {                                                                                                              \
            fprintf(stderr, "[FAIL] %s:%d  %s\n", __FILE__, __LINE__, #cond);                                          \
            std::exit(1);                                                                                              \
        }                                                                                                              \
    } while (0)

int main(int argc, char *argv[])
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication qtApp(argc, argv);

    nextpilot::plotscope::product::IProductConfiguration spec;
    spec.id = QStringLiteral("startup-test");
    spec.displayName = QStringLiteral("Startup Test");
    spec.workspaceFolder = QStringLiteral("/tmp/ps-workspace-root");

    const QString kExtensionsRoot = QStringLiteral("/tmp/ps-extensions-root");
    nextpilot::plotscope::workbench::Workbench workbench(spec, QString(), kExtensionsRoot);
    workbench.startup();
    auto *window = &workbench;

    CHECK(window->windowTitle() == spec.displayName);
    CHECK(window->commandRegistry() != nullptr);
    CHECK(window->commandRegistry()->getCommands().size() > 0);
    CHECK(window->menuWidget() != nullptr);
    CHECK(window->services() != nullptr);
    CHECK(window->viewsService() != nullptr);
    CHECK(window->editorService() != nullptr);
    CHECK(window->viewProviderService()->provider(QStringLiteral("workbench.panel.output")) != nullptr);
    CHECK(window->editorResolver()->providerFor(QStringLiteral("workbench.editor.settings2")) != nullptr);
    // files 是标准内置 contribution：Activity Bar 有且只有 File Explorer 一个入口。
    CHECK(window->viewsService()->containersIn(QStringLiteral("activitybar")).size() == 1);
    // 壳视图声明：panel 一个容器、output/markers/repl 三个内置视图（对位 VSCode contrib）。
    CHECK(window->viewsRegistry()->containersOf(QStringLiteral("core.workbench")).size() == 1);
    CHECK(window->viewsRegistry()->viewsIn(QStringLiteral("workbench.panel")).size() == 3);
    CHECK(window->viewProviderService()->provider(QStringLiteral("workbench.panel.markers")) != nullptr);
    CHECK(window->viewProviderService()->provider(QStringLiteral("workbench.panel.repl")) != nullptr);
    // 壳 Ribbon：3 页、8 组；来自内置扩展 contributes，不是工作台硬编码。
    const auto extensions = window->extensionService()->getExtensions();
    CHECK(nextpilot::plotscope::workbench::ribbonPagesOf(extensions).size() == 3);
    CHECK(nextpilot::plotscope::workbench::ribbonGroupsOf(extensions, QStringLiteral("ribbon.page.home")).size() == 1);
    CHECK(nextpilot::plotscope::workbench::ribbonGroupsOf(extensions, QStringLiteral("ribbon.page.file")).size() == 4);
    CHECK(nextpilot::plotscope::workbench::ribbonGroupsOf(extensions, QStringLiteral("ribbon.page.view")).size() == 3);
    CHECK(window->services()->accessor().get(nextpilot::plotscope::workbench::Extensions::ConfigurationService) !=
          nullptr);
    CHECK(window->services()->accessor().get(nextpilot::plotscope::workbench::Extensions::StatusbarService) != nullptr);
    // A0-M7h：组合根必须把五个 platform 服务注册到容器，且类型化取用成功。
    auto *workspace = window->services()->accessor().get(nextpilot::plotscope::workbench::Extensions::WorkspaceService);
    auto *environment =
        window->services()->accessor().get(nextpilot::plotscope::workbench::Extensions::EnvironmentService);
    CHECK(workspace != nullptr);
    CHECK(environment != nullptr);
    CHECK(window->services()->accessor().get(nextpilot::plotscope::workbench::Extensions::NotificationService) !=
          nullptr);
    CHECK(window->services()->accessor().get(nextpilot::plotscope::workbench::Extensions::DialogService) != nullptr);
    CHECK(window->services()->accessor().get(nextpilot::plotscope::workbench::Extensions::TelemetryService) != nullptr);
    // A0-M7h 消费端接线证据：入口注入的工作区/扩展目录真实流进服务，被消费方按同一份事实取用。
    CHECK(workspace->workspaceFolders() == QStringList{spec.workspaceFolder});
    CHECK(workspace->rootPath() == spec.workspaceFolder);
    CHECK(environment->extensionsDir() == kExtensionsRoot);

    QString commandError;
    const bool commandOk = window->invokeCommand(QStringLiteral("theme.toggle"), &commandError);
    if (!commandOk)
        fprintf(stderr, "[FAIL] invokeCommand theme.toggle: %s\n", qPrintable(commandError));
    CHECK(commandOk);

    // 阶段3（对位 VSCode 基准 Action2）：registerAction2 注册的命令 run(accessor) 经
    // accessor.get(LayoutService) 访问各 Part 显隐。执行它们验证 accessor provider 注入 +
    // LayoutService 注册 + run 全链路。三条动作分属基准 layoutActions.ts / panelActions.ts /
    // auxiliaryBarActions.ts，逐一验证。
    const QStringList layoutActions = {
        QStringLiteral("workbench.action.toggleSidebarVisibility"), // layoutActions.ts:343
        QStringLiteral("workbench.action.togglePanel"),             // panelActions.ts TogglePanelAction
        QStringLiteral("workbench.action.toggleAuxiliaryBar"),      // auxiliaryBarActions.ts ToggleAuxiliaryBarAction
    };
    for (const QString &actionId : layoutActions)
    {
        CHECK(window->commandRegistry()->hasHandler(actionId));
        QString actionError;
        const bool actionOk = window->invokeCommand(actionId, &actionError);
        if (!actionOk)
            fprintf(stderr, "[FAIL] Action2 %s: %s\n", qPrintable(actionId), qPrintable(actionError));
        CHECK(actionOk);
    }

    // Ribbon 是 Command 背后 UI 的展示面：删掉旧 workbenchActions 的手工菜单项后，
    // 三条显隐动作仍须由各自 Action2 descriptor 经 MenuRegistry 挂进视图页面板组。
    auto *menus = &nextpilot::plotscope::workbench::menuRegistry();
    CHECK(menus != nullptr);
    if (menus)
    {
        const auto viewItems =
            menus->getMenuItems(nextpilot::plotscope::workbench::MenuId::menubar(QStringLiteral("ribbon.page.view")));
        for (const QString &actionId : layoutActions)
        {
            bool shown = false;
            for (const auto &item : viewItems)
                if (item.command == actionId && item.group == QStringLiteral("ribbon.group.view.panels"))
                    shown = true;
            if (!shown)
                fprintf(stderr, "[FAIL] Ribbon 视图页缺少命令展示项: %s\n", qPrintable(actionId));
            CHECK(shown);
        }
    }

    fprintf(stdout, "[ok] Workbench::startup 命令层与部件就位\n");
    return 0;
}
