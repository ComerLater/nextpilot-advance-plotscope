#pragma once

// 状态栏贡献：本包全部状态栏条目，一个类一处登记。
//   data.dataset.count   左侧「数据集: N」，订阅 DatasetRegistry 增删刷新
//   data.load.progress   左侧「就绪/加载中…/加载失败」，由 data.load 按 id 推送文案
// 不注册命令、不铺 Ribbon。相位 BlockRestore：中枢已由 DataServiceContribution 建好。

#include "base/common/lifecycle.h"
#include "workbench/common/contributions.h"

#include <QVector>
#include <memory>

namespace nextpilot::plotscope {
namespace workbench {
class IStatusbarService;
class IStatusbarEntryAccessor;
} // namespace workbench
} // namespace nextpilot::plotscope

namespace nextpilot::plotscope::contrib::data {

class StatusBarContribution final : public nextpilot::plotscope::workbench::IWorkbenchContribution,
                                    public nextpilot::plotscope::base::IDisposable
{
public:
    using ServicesAccessor = nextpilot::plotscope::instantiation::ServicesAccessor;
    explicit StatusBarContribution(const ServicesAccessor &accessor);
    ~StatusBarContribution() override;

    StatusBarContribution(const StatusBarContribution &) = delete;
    StatusBarContribution &operator=(const StatusBarContribution &) = delete;

    void dispose() override;

private:
    void registerDatasetCount();
    void registerLoadProgress();
    void updateDatasetCount();
    void unregister();

    nextpilot::plotscope::workbench::IStatusbarService *m_statusbar = nullptr;
    nextpilot::plotscope::workbench::IStatusbarEntryAccessor *m_datasetCountEntry = nullptr;
    QVector<std::shared_ptr<nextpilot::plotscope::base::IDisposable>> m_otherEntries;
    bool m_registered = false;
};

} // namespace nextpilot::plotscope::contrib::data
