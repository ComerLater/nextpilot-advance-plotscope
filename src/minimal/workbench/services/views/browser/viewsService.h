#pragma once

// 视图服务（VSCode 对位 workbench 侧 `ViewsService`）：声明读回 + 打开并摆放。
//
// 声明读回走 ViewsRegistry，创建走 ViewProviderRegistry 的工厂，摆放走 `Layout`，
// 复用的 widget 簿记在本类内部。对位基准 views 注册表与 webview/tree provider 两面分离。
// 模块只见接口，不见 workbench:: 类型。

#include "workbench/services/views/common/viewsService.h"
#include "workbench/common/views.h"
#include "platform/commands/common/commands.h"

#include <QHash>
#include <QPointer>

#include <functional>

class QMainWindow;
class QWidget;

namespace nextpilot::plotscope::workbench {
class Workbench;
}

namespace nextpilot::plotscope::workbench {

class ActivitybarPart;
class EditorPart;
class Layout;
class SidebarPart;

class ViewsService final : public nextpilot::plotscope::workbench::IViewsService
{
public:
    ViewsService(nextpilot::plotscope::workbench::ViewsRegistry &declarations,
                 nextpilot::plotscope::workbench::ViewProviderRegistry &providers,
                 nextpilot::plotscope::workbench::Workbench &workbench,
                 nextpilot::plotscope::workbench::ICommands *executor, Layout *layout, EditorPart *editor,
                 SidebarPart *sidebar, ActivitybarPart *activitybar, QMainWindow *window);

    QList<nextpilot::plotscope::workbench::ContributedViewContainer> containersIn(const QString &area) const override;
    QList<nextpilot::plotscope::workbench::ContributedView> viewsInContainer(const QString &containerId) const override;
    nextpilot::plotscope::workbench::ContributedViewContainer containerForId(const QString &containerId) const override;
    nextpilot::plotscope::workbench::ContributedView viewForId(const QString &viewId) const override;
    bool registerViewProvider(const QString &viewId, nextpilot::plotscope::workbench::ViewFactory factory,
                              const QString &owner) override;
    QWidget *openView(const QString &viewId) override;
    int closeViewsOfOwner(const QString &owner) override;

    // `contributes.views[].when` 求值器由工作台注入；未注入时按“空 when 恒真”处理。
    using WhenEvaluator = std::function<bool(const QString &)>;
    void setWhenEvaluator(WhenEvaluator evaluator) { m_whenEvaluator = std::move(evaluator); }

private:
    bool viewVisible(const nextpilot::plotscope::workbench::ContributedView &view) const;
    nextpilot::plotscope::workbench::ViewsRegistry &m_declarations;
    nextpilot::plotscope::workbench::ViewProviderRegistry &m_providers;
    nextpilot::plotscope::workbench::Workbench &m_workbench;
    nextpilot::plotscope::workbench::ICommands *m_executor = nullptr; // 借用
    Layout *m_layout = nullptr;                                       // 借用
    EditorPart *m_editor = nullptr;                                   // 借用
    SidebarPart *m_sidebar = nullptr;                                 // 借用
    ActivitybarPart *m_activitybar = nullptr;                         // 借用
    QMainWindow *m_window = nullptr;                                  // 借用，无 dock 宿主时兜底
    WhenEvaluator m_whenEvaluator;                                    // 工作台注入的上下文求值器

    // 已开簿记：viewId → 已 dock 的活实例（页签关掉后 QPointer 自动失效）。
    QHash<QString, QPointer<QWidget>> m_open;
};

} // namespace nextpilot::plotscope::workbench
