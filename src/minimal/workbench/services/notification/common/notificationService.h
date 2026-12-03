#pragma once

// VSCode `workbench/services/notification/common/notificationService.ts` 的最小对位：
// 默认通知服务实现（接口 INotificationService 在 platform/notification/common/notification.h）。
// 只发布 didNotify 信号（对位官方 onDidAddNotification），不保留历史；实例归组合根。

#include "platform/notification/common/notification.h"

#include <QObject>

namespace nextpilot::plotscope::notification {

class NotificationService final : public QObject, public INotificationService
{
    Q_OBJECT
public:
    explicit NotificationService(QObject *parent = nullptr);

    void notify(Severity severity, const QString &message, const QString &source = QString()) override;

Q_SIGNALS:
    void didNotify(const INotification &notification);
};

} // namespace nextpilot::plotscope::notification
