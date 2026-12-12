#pragma once

// 对位 VSCode `workbench/browser/parts/notifications/notificationsStatus.ts`：
// 通知中心状态栏项（bell / bell-dot + 未读计数）。NotificationsStatus 随通知模型变化，
// 往状态栏登记 1 个项：status.notifications。
// 基准项：name "Notifications"、command 切换通知中心、RIGHT、priority 最右
// （基准 Number.NEGATIVE_INFINITY）；本仓 addEntry 收 int，用 INT_MIN 承载"最右"。
// codicon $(bell)/$(bell-dot) 在 QLabel 无解析，按结构性差异降级为 Unicode 铃铛字符，
// 未读数 / 进度中数如实显示——这点与基准内容语义一致（有未读或进度中即高亮）。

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
