#include "workbench/services/notification/common/notificationService.h"

#include <QDateTime>

namespace nextpilot::plotscope::notification {

NotificationService::NotificationService(QObject *parent) : QObject(parent) {}

// 对位基准 notify(notification): INotificationHandle。
std::unique_ptr<INotificationHandle> NotificationService::notify(const INotification &notification)
{
    INotification item = notification;
    if (item.timestampMs == 0)
        item.timestampMs = QDateTime::currentMSecsSinceEpoch();
    Q_EMIT didNotify(item);
    // 本仓无通知中心 UI（状态栏投影），返回 NoOp 句柄（对位基准 NoOpNotification）。
    return std::make_unique<NoOpNotification>();
}

} // namespace nextpilot::plotscope::notification
