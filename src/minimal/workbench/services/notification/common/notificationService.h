#pragma once

// VSCode `workbench/services/notification/common/notificationService.ts` 的 C++ 对位。
// 默认通知服务实现（接口 INotificationService 在 platform/notification/common/notification.h）。
// 持有 NotificationsModel（通知历史 + 变更事件 + status + filter），filter 持久化到
// IStorageService（对位基准 storageService + GLOBAL/PER_SOURCE_FILTER_SETTINGS_KEY）。
// 保留 didNotify 信号（本仓承载，对位官方 onDidAddNotification），兼容既有订阅。

#include "platform/notification/common/notification.h"
#include "workbench/common/notifications.h"
#include "platform/storage/common/storage.h"

#include <QObject>

namespace nextpilot::plotscope::notification {

class NotificationService final : public QObject, public INotificationService
{
    Q_OBJECT
public:
    // storage 可空：headless 测试不接存储时 filter 只在内存。
    explicit NotificationService(storage::IStorageService *storage = nullptr, QObject *parent = nullptr);
    ~NotificationService() override;

    workbench::NotificationsModel &model() { return m_model; }
    const workbench::NotificationsModel &model() const { return m_model; }

    // 对位基准 filter API。
    void setFilter(NotificationsFilter filter) override;
    void setFilter(const INotificationSourceFilter &filter) override;
    NotificationsFilter getFilter(const INotificationSource *source = nullptr) const override;
    QList<INotificationSourceFilter> getFilters() const override;
    void removeFilter(const QString &sourceId) override;
    std::unique_ptr<base::IDisposable> onDidChangeFilter(std::function<void()> listener) override;

    std::unique_ptr<INotificationHandle> notify(const INotification &notification) override;
    std::unique_ptr<INotificationHandle> prompt(Severity severity, const QString &message,
                                                const QList<PromptChoice> &choices,
                                                const IPromptOptions &options = {}) override;
    std::unique_ptr<IStatusHandle> status(const QString &message, const IStatusMessageOptions &options = {}) override;

Q_SIGNALS:
    // 本仓承载：对位官方 onDidAddNotification，兼容既有订阅测试。
    void didNotify(const INotification &notification);

private:
    void loadFilters();
    void persistFilters();

    // 对位基准 NotificationService.toStorageScope(options)：neverShowAgain.scope → StorageScope。
    storage::StorageScope toStorageScope(const INeverShowAgainOptions &options) const;
    // 对位基准 notify/prompt 里 neverShowAgain 的持久化 key 判定。
    bool neverShowAgainDismissed(const QString &id, storage::StorageScope scope) const;
    void storeNeverShowAgain(const QString &id, storage::StorageScope scope);

    workbench::NotificationsModel m_model;
    storage::IStorageService *m_storage = nullptr; // 借用，生命周期归服务容器
    std::unique_ptr<base::IDisposable> m_changeSub;
};

} // namespace nextpilot::plotscope::notification
