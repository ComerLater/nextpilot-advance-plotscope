#pragma once

// 命令贡献：本包全部命令与命令呈现，一个类一处登记。
//   data.dataset.add / clear / list —— 数据集增删查
//   data.load / data.load.pick      —— 文件载入与导入对话框
// 不持有数据中枢（handlers 调用时经 dataService() 取），不铺 Ribbon、不碰状态栏：
// 菜单项在 RibbonContribution，状态栏条目在 StatusBarContribution。

#include "base/common/lifecycle.h"
#include "workbench/common/contributions.h"

#include <QVector>
#include <memory>

namespace nextpilot::plotscope {
namespace commands {
class ICommandService;
} // namespace commands
namespace workbench {
class IEditorService;
class IStatusbarService;
} // namespace workbench
} // namespace nextpilot::plotscope

namespace nextpilot::plotscope::contrib::data {

class CommandsContribution final : public nextpilot::plotscope::workbench::IWorkbenchContribution,
                                   public nextpilot::plotscope::base::IDisposable
{
public:
    using ServicesAccessor = nextpilot::plotscope::instantiation::ServicesAccessor;
    explicit CommandsContribution(const ServicesAccessor &accessor);
    ~CommandsContribution() override;

    CommandsContribution(const CommandsContribution &) = delete;
    CommandsContribution &operator=(const CommandsContribution &) = delete;

    void dispose() override;

private:
    void registerDatasetCommands();
    void registerLoadCommands();
    void unregister();

    nextpilot::plotscope::commands::ICommandService *m_commands = nullptr;
    nextpilot::plotscope::workbench::IEditorService *m_editors = nullptr;
    nextpilot::plotscope::workbench::IStatusbarService *m_statusbar = nullptr;
    QVector<std::shared_ptr<nextpilot::plotscope::base::IDisposable>> m_disposables;
    bool m_registered = false;
};

} // namespace nextpilot::plotscope::contrib::data
