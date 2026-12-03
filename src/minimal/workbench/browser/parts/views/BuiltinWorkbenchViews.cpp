#include "WorkbenchViewContributions.h"

namespace nextpilot::plotscope::workbench {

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
    // 声明与装配；工作台不再声明自造的 diagnostics 视图。

    return doc;
}

} // namespace nextpilot::plotscope::workbench
