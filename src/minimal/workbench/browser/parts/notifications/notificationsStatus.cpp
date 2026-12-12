#include "parts/notifications/notificationsStatus.h"

#include "workbench/browser/parts/statusbar/statusbarPart.h"
#include "workbench/common/notifications.h"
#include "workbench/services/notification/common/notificationService.h"
#include "editor/browser/services/contribution.h"
#include "platform/instantiation/common/instantiation.h"

#include <climits>

#include <memory>

namespace nextpilot::plotscope::workbench {

// NotificationService 实现在 notification 命名空间（workbench 下无同名子命名空间）。
using ConcreteNotificationService = ::nextpilot::plotscope::notification::NotificationService;

namespace {

const QLatin1String kNotificationsName("Notifications");
const QLatin1String kCmdNotifications("workbench.action.toggleNotifications");

// codicon $(bell)/$(bell-dot) 在 QLabel 无解析（结构性差异），用 Unicode 铃铛承载；
// 基准语义：有未读/进度中显示 bell-dot（带点），否则 bell。

workbench::IStatusbarEntry makeBellEntry(const QString &text, const QString &tooltip)
{
    workbench::IStatusbarEntry e;
    e.name = kNotificationsName;
    e.text = text;
    e.ariaLabel = kNotificationsName;
    e.tooltip = tooltip;
    e.command = kCmdNotifications;
    return e;
}

} // namespace

NotificationsStatus::NotificationsStatus(const instantiation::ServicesAccessor &accessor)
    : m_statusbar(accessor.get(Extensions::StatusbarSpecs)),
      m_notificationService(accessor.get(Extensions::NotificationService))
{
    if (!m_statusbar || !m_notificationService)
        return;

    // 对位基准 addEntry(statusProperties, 'status.notifications', alignment, priority)：
    // RIGHT，priority = Number.NEGATIVE_INFINITY → 本仓 INT_MIN（最右）。
    m_item = m_statusbar->addEntry(makeBellEntry(QStringLiteral("\xF0\x9F\x94\x94"), QStringLiteral("Notifications")),
                                   QStringLiteral("status.notifications"), StatusbarAlignment::RIGHT, INT_MIN);

    // 通知变更订阅（对位基准 registerListeners）。具体实现持有 NotificationsModel。
    if (auto *concrete = dynamic_cast<ConcreteNotificationService *>(m_notificationService))
    {
        auto &model = concrete->model();
        m_notificationSub = model.onDidChangeNotification([this](const NotificationChangeEvent &) { refresh(); });
        m_filterSub = model.onDidChangeFilter([this]() { refresh(); });
    }
    refresh();
}

NotificationsStatus::~NotificationsStatus() { dispose(); }

void NotificationsStatus::refresh()
{
    if (!m_item)
        return;

    int unread = 0;
    int inProgress = 0;
    if (auto *concrete = dynamic_cast<ConcreteNotificationService *>(m_notificationService))
    {
        for (NotificationViewItem *n : concrete->model().notifications())
        {
            if (n && n->progress().active())
                ++inProgress;
            if (n && n->visible())
                ++unread;
        }
    }

    // 基准：有未读或进度中 → bell-dot（高亮），否则 bell。
    QString text = QStringLiteral("\xF0\x9F\x94\x94"); // 🔔
    if (unread > 0 || inProgress > 0)
        text += QStringLiteral("\xE2\x80\xA2"); // •
    if (unread > 1)
        text += QString::number(unread);
    m_item->setText(text);
}

void NotificationsStatus::dispose()
{
    m_filterSub.reset();
    m_notificationSub.reset();
    if (m_item)
    {
        m_item->dispose();
        m_item = nullptr;
    }
}

namespace {
struct NotificationsStatusRegistration
{
    NotificationsStatusRegistration() noexcept
    {
        registerWorkbenchContribution2(
            QStringLiteral("workbench.contrib.notificationsStatus"),
            [](const instantiation::ServicesAccessor &a) { return std::make_unique<NotificationsStatus>(a).release(); },
            WorkbenchPhase::AfterRestored);
    }
};
[[maybe_unused]] const NotificationsStatusRegistration g_notificationsStatusRegistration;
} // namespace

} // namespace nextpilot::plotscope::workbench
