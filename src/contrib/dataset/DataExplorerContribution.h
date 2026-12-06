#pragma once

// 数据集树贡献：声明 activitybar 容器 + 数据视图，注册 view provider 显示数据集树。
// 对位 VSCode ExplorerViewletViewsContribution：声明 viewsContainers/views → ViewsRegistry，
// provider → ViewProviderService，全部 IDisposable/undeclare 精确撤销。

#include "base/common/lifecycle.h"
#include "workbench/common/contributions.h"

#include <memory>

namespace nextpilot::plotscope {
namespace commands {
class ICommandService;
}
namespace workbench {
class ViewsRegistry;
class ViewProviderService;
class IEditorService;
} // namespace workbench
} // namespace nextpilot::plotscope

namespace nextpilot::plotscope::contrib::data {

class DataExplorerContribution final : public nextpilot::plotscope::workbench::IWorkbenchContribution,
                                       public nextpilot::plotscope::base::IDisposable
{
public:
    using ServicesAccessor = nextpilot::plotscope::instantiation::ServicesAccessor;
    explicit DataExplorerContribution(const ServicesAccessor &accessor);
    ~DataExplorerContribution() override;

    DataExplorerContribution(const DataExplorerContribution &) = delete;
    DataExplorerContribution &operator=(const DataExplorerContribution &) = delete;

    void dispose() override;

private:
    void rollback();
    void unregister();

    nextpilot::plotscope::workbench::ViewsRegistry *m_declarations = nullptr;
    nextpilot::plotscope::workbench::ViewProviderService *m_providers = nullptr;
    nextpilot::plotscope::commands::ICommandService *m_commands = nullptr;
    nextpilot::plotscope::workbench::IEditorService *m_editors = nullptr;
    std::unique_ptr<nextpilot::plotscope::base::IDisposable> m_viewRegistration;
    std::unique_ptr<nextpilot::plotscope::base::IDisposable> m_openCommand;
    bool m_registered = false;
};

} // namespace nextpilot::plotscope::contrib::data
