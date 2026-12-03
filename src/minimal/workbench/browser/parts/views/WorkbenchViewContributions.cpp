#include "WorkbenchViewContributions.h"

#include "OutputPanel.h"

#include "workbench/services/views/common/viewsService.h"
#include "workbench/common/views/ViewRegistry.h"
#include "platform/instantiation/common/instantiationService.h"

// 注册半（复审必修 2）：工厂实现留 gui/views、经头文件导出，本 TU 在 gui 层
// 经 IViewsService 装配口登记（A2d 第⑤步：工作台不再直查 ViewRegistry）；
// 骨架自有：输出 panel（workbench.panel.output）。
// workbench.panel.markers（问题/诊断）/ workbench.panel.repl 的声明与 provider 归
// 内置呈现模块（script gui），对位 VSCode 内置 contrib（markers / debug），
// 工作台不代声明也不代注册；自造的 DiagnosticsPanel 已删，诊断沿用 VSCode problems 机制。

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

    // 问题/诊断视图（workbench.panel.markers）由 VSCode 内置 contrib（script gui）
    // 声明与装配；工作台不声明自造的 diagnostics 视图。

    return doc;
}

} // namespace nextpilot::plotscope::workbench
