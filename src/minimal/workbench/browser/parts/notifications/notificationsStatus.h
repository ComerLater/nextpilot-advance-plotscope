#pragma once

// 对位 VSCode `workbench/browser/parts/notifications/notificationsStatus.ts`：
// 通知中心状态栏项（bell / bell-dot + 未读计数）。NotificationsStatus 随通知模型变化，
// 往状态栏登记 1 个项：status.notifications。
// 基准项：name "Notifications"、command 切换通知中心、RIGHT、priority 最右
// （基准 Number.NEGATIVE_INFINITY）；本仓 addEntry 收 int，用 INT_MIN 承载"最右"。
// codicon $(bell)/$(bell-dot) 内嵌在 text 里（基准同款），渲染层解析成 :/icons/bell*.svg；
// 有未读/进度中即切 bell-dot 高亮，未读数进 tooltip——与基准内容语义一致。
// command 在 notifications.showList/hideList 间随通知中心可见性切换、showBeak 同步——由宿主
// Workbench 在开合通知中心时经 StatusbarService::updateEntryProperties 刷新（本仓无基准的
// context 注入，对位基准 vs/workbench/browser/parts/notifications/notificationsStatus.ts:90,92 的 update()）。

#include "workbench/common/contributions.h"
#include "base/common/lifecycle.h"
#include "platform/instantiation/common/instantiation.h"

#include <memory>

namespace nextpilot::plotscope::statusbar {
class StatusBarItem;
class StatusbarService;
} // namespace nextpilot::plotscope::statusbar
namespace nextpilot::plotscope::notification {
class INotificationService;
} // namespace nextpilot::plotscope::notification

namespace nextpilot::plotscope::workbench {

class NotificationsStatus final : public IWorkbenchContribution, public base::IDisposable
{
public:
    static constexpr const char *ID = "workbench.contrib.notificationsStatus";

    explicit NotificationsStatus(const instantiation::ServicesAccessor &accessor);
    ~NotificationsStatus() override;

    void dispose() override;

private:
    void refresh();

    ::nextpilot::plotscope::statusbar::StatusbarService *m_statusbar = nullptr;
    ::nextpilot::plotscope::notification::INotificationService *m_notificationService = nullptr;
    ::nextpilot::plotscope::statusbar::StatusBarItem *m_item = nullptr;

    // 通知模型变更订阅（onDidChangeNotification / onDidChangeFilter）。
    std::unique_ptr<base::IDisposable> m_notificationSub;
    std::unique_ptr<base::IDisposable> m_filterSub;
};

} // namespace nextpilot::plotscope::workbench
