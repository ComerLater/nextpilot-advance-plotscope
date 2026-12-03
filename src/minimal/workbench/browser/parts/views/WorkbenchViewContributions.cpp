#include "WorkbenchViewContributions.h"

#include "OutputPanel.h"
#include "workbench/contrib/markers/browser/ProblemsView.h"
#include "workbench/contrib/debug/browser/DebugConsole.h"

#include "workbench/services/views/common/viewsService.h"
#include "workbench/common/views/ViewRegistry.h"
#include "platform/instantiation/common/instantiationService.h"

// 注册半：工厂实现留在各自 contrib（output / markers / debug），经头文件导出，
// 本 TU 在 gui 层经 IViewsService 装配口登记（工作台不再直查 ViewRegistry）。
// 骨架自有三个底部面板：输出（workbench.panel.output）、问题（workbench.panel.markers）、
// 调试控制台（workbench.panel.repl）——对位 VSCode 内置 contrib（output / markers / debug）。
// 数据源同为 Workbench 的 LogService，零业务依赖。自造 DiagnosticsPanel 已删。

namespace nextpilot::plotscope::workbench {

namespace {
constexpr nextpilot::plotscope::instantiation::ServiceIdentifier<nextpilot::plotscope::workbench::ViewRegistry>
    kViewRegistryId{"views.registry"};
} // namespace

bool registerWorkbenchViews(instantiation::InstantiationService *services)
{
    if (!services)
        return false;
    // 装配口直接落注册表（views.registry）：provider 安装早于工作台构建，工作台内 ViewsService
    // 尚未注册（它由 MainWindow 装配时登记）。读回/打开仍经 IViewsService。
    auto *views = services->accessor().get(kViewRegistryId);
    if (!views)
        return false;

    const QString owner = QStringLiteral("core.workbench");
    bool ok = true;
    ok &= views->registerViewProvider(QStringLiteral("workbench.panel.output"), &createOutputPanel, owner);
    ok &= views->registerViewProvider(QStringLiteral("workbench.panel.markers"), &createProblemsView, owner);
    ok &= views->registerViewProvider(QStringLiteral("workbench.panel.repl"), &createDebugConsole, owner);
    return ok;
}

// 声明半：panel 容器与 output 视图。对位 VSCode `output.contribution.ts` 的
// registerViewContainer + registerViews（各 contrib 自包含声明与装配）；本仓把
// 声明集中在此 TU，作为 core.workbench 内置扩展登记。原独立文件
// BuiltinWorkbenchViews.cpp 因基准无此概念而并入本 TU（落位表 §5 归并去向）。
ContributesDoc builtinWorkbenchViewContributes()
{
    ContributesDoc doc;
    doc.owner = QStringLiteral("core.workbench");

    ContributedViewContainer panel;
    panel.id = QStringLiteral("workbench.panel");
    panel.title = QStringLiteral("面板");
    panel.area = QStringLiteral("panel");
    panel.order = 0;
    doc.viewContainers.append(panel);

    ContributedView view;
    view.container = QStringLiteral("workbench.panel");
    view.id = QStringLiteral("workbench.panel.output");
    view.name = QStringLiteral("输出");
    view.icon = QStringLiteral("output");
    view.order = 0;
    doc.views.append(view);

    // 问题面板（对位 VSCode markersView.ts）：只收 warn/error 的消息清单。
    view.id = QStringLiteral("workbench.panel.markers");
    view.name = QStringLiteral("问题");
    view.icon = QStringLiteral("problems");
    view.order = 1;
    doc.views.append(view);

    // 调试控制台（对位 VSCode debug console）：只收 debug 级别事件。
    view.id = QStringLiteral("workbench.panel.repl");
    view.name = QStringLiteral("调试控制台");
    view.icon = QStringLiteral("debug_console");
    view.order = 2;
    doc.views.append(view);

    return doc;
}

} // namespace nextpilot::plotscope::workbench
