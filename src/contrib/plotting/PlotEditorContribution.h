#pragma once

#include "base/common/lifecycle.h"
#include "workbench/common/contributions.h"
#include "platform/instantiation/common/instantiation.h"

#include <memory>
#include <vector>

namespace nextpilot::plotscope::workbench {
class EditorResolverService;
class IStatusbarService;
class IStatusbarEntryAccessor;
}
namespace nextpilot::plotscope::plot {
class PlotEditorProvider;
}

namespace nextpilot::plotscope::plot {

// 绘图页作为普通 Workbench Contribution 接入：声明 customEditor 并注册 provider。
// owner 与 contribution id 一致，重复 id 由注册表拒绝。
class PlotEditorContribution final : public nextpilot::plotscope::workbench::IWorkbenchContribution,
                                     public nextpilot::plotscope::base::IDisposable
{
public:
    explicit PlotEditorContribution(const nextpilot::plotscope::instantiation::ServicesAccessor &accessor);
    ~PlotEditorContribution() override = default;

    void dispose() override;

private:
    void registerRibbon();
    void unregisterRibbon();
    void registerStatusbar();

    nextpilot::plotscope::workbench::EditorResolverService *m_registry = nullptr;
    nextpilot::plotscope::workbench::IStatusbarService *m_statusbar = nullptr;
    nextpilot::plotscope::workbench::IStatusbarEntryAccessor *m_cursorStatus = nullptr;
    std::unique_ptr<PlotEditorProvider> m_provider;
    std::unique_ptr<nextpilot::plotscope::base::IDisposable> m_registration;
    // Ribbon 命令/菜单项注册句柄：按 token 精确撤销（VSCode IDisposable 语义）。
    std::vector<std::unique_ptr<nextpilot::plotscope::base::IDisposable>> m_ribbonDisposables;
    bool m_ribbonRegistered = false;
};

} // namespace nextpilot::plotscope::plot
