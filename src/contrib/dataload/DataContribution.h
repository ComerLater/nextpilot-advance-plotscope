#pragma once

// 数据工作台贡献：持有数据中枢（DataService），注册数据命令、Ribbon 页与状态栏。
// 对位 VSCode 内置 workbench contribution：构造函数注入 ServicesAccessor，
// 运行层注册拿到 IDisposable，dispose 精确撤销。不复活老 DataModule/Intent/IWorkspace。

#include "DataService.h"
#include "base/common/lifecycle.h"
#include "workbench/common/contributions.h"

#include <QVector>
#include <memory>

namespace nextpilot::plotscope {
namespace commands {
class ICommandService;
}
namespace workbench {
class IStatusbarService;
class IStatusbarEntryAccessor;
} // namespace workbench
} // namespace nextpilot::plotscope

namespace nextpilot::plotscope::contrib::data {

class DataContribution final : public nextpilot::plotscope::workbench::IWorkbenchContribution,
                               public nextpilot::plotscope::base::IDisposable
{
public:
    using ServicesAccessor = nextpilot::plotscope::instantiation::ServicesAccessor;
    explicit DataContribution(const ServicesAccessor &accessor);
    ~DataContribution() override;

    DataContribution(const DataContribution &) = delete;
    DataContribution &operator=(const DataContribution &) = delete;

    void dispose() override;

private:
    void registerCommands();
    void registerRibbon();
    void registerStatusbar();
    void updateDatasetCount();
    void unregister();

    ServicesAccessor m_accessor;
    nextpilot::plotscope::commands::ICommandService *m_commands = nullptr;
    nextpilot::plotscope::workbench::IStatusbarService *m_statusbar = nullptr;
    nextpilot::plotscope::workbench::IStatusbarEntryAccessor *m_datasetCountEntry = nullptr;
    // 数据中枢随本贡献生命周期：进程级访问器指向它，dispose 时一并释放。
    std::unique_ptr<nextpilot::plotscope::data::DataService> m_serviceOwner;
    QVector<std::shared_ptr<nextpilot::plotscope::base::IDisposable>> m_disposables;
    bool m_registered = false;
};

} // namespace nextpilot::plotscope::contrib::data
