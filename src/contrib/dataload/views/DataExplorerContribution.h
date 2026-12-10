#pragma once

// 数据集树贡献：声明 activitybar 容器 + 数据视图，注册 view provider 显示数据集树。
// 对位 VSCode ExplorerViewletViewsContribution：声明 viewsContainers/views → ViewsRegistry，
// provider → ViewProviderService，全部 IDisposable/undeclare 精确撤销。

#include "base/common/lifecycle.h"
#include "workbench/common/contributions.h"

#include <QVector>
#include <memory>

class QWidget;

namespace nextpilot::plotscope {
namespace commands {
class ICommandService;
}
namespace data {
class IDatasetService;
}
namespace dialogs {
class IFileDialogService;
}
namespace notification {
class INotificationService;
}
namespace workbench {
class ViewsRegistry;
class ViewProviderService;
class IEditorService;
} // namespace workbench
} // namespace nextpilot::plotscope

namespace nextpilot::plotscope::contrib::data {

// 数据源树视图工厂（视图层 provider 的底层实现，领域扩展的测试/诊断入口）。
// 对位老机制 createDatasetTreePanel：从构造注入的数据领域服务读 sources/datasets 建树。
// editors 可为 nullptr（仅双击降级开表时用到）；parent 为停靠宿主。
// service/notify 由调用方经契约解析后传入 widgets，widget 不读进程级全局函数；
// notify/fileDialogs 可为 nullptr（headless）。
QWidget *createDataSourceTree(nextpilot::plotscope::workbench::IEditorService *editors,
                              nextpilot::plotscope::data::IDatasetService *service,
                              nextpilot::plotscope::notification::INotificationService *notify,
                              nextpilot::plotscope::dialogs::IFileDialogService *fileDialogs, QWidget *parent);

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
    // 本贡献注册的数据命令 token（data.table.open / data.remove / data.pause / …）。
    QVector<std::shared_ptr<nextpilot::plotscope::base::IDisposable>> m_commandTokens;
    bool m_registered = false;
};

} // namespace nextpilot::plotscope::contrib::data
