#include "workbench/services/notification/common/notificationService.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>

namespace nextpilot::plotscope::notification {

// 对位基准 notificationService.ts:52-53 的 storage key。
static const char *GLOBAL_FILTER_KEY = "notifications.doNotDisturbMode";
static const char *PER_SOURCE_FILTER_KEY = "notifications.perSourceDoNotDisturbMode";

NotificationService::NotificationService(storage::IStorageService *storage, QObject *parent)
    : QObject(parent), m_storage(storage)
{
    loadFilters();
    // 对位基准 registerListeners：ADD 时把 source 登记进 per-source filter（默认 OFF）。
    m_changeSub = m_model.onDidChangeNotification([this](const workbench::NotificationChangeEvent &event) {
        if (event.kind != workbench::NotificationChangeType::Add || !event.item)
            return;
        const auto &n = event.item->data();
        if (!n.sourceId.isEmpty())
        {
            bool known = false;
            for (const auto &f : m_model.sourceFilters())
                if (f.source.id == n.sourceId)
                    known = true;
            if (!known)
                setFilter(INotificationSourceFilter{{n.sourceId, n.source}, NotificationsFilter::Off});
        }
    });
}

NotificationService::~NotificationService()
{
    if (m_changeSub)
        m_changeSub->dispose();
}

void NotificationService::loadFilters()
{
    if (!m_storage)
        return;
    const bool global = m_storage->getBoolean(GLOBAL_FILTER_KEY, storage::StorageScope::Application, false);
    m_model.setFilter(global ? NotificationsFilter::Error : NotificationsFilter::Off);

    const QJsonArray arr =
        m_storage->getObject(PER_SOURCE_FILTER_KEY, storage::StorageScope::Application, QJsonObject{})
            .value(QStringLiteral("filters"))
            .toArray();
    for (const auto &value : arr)
    {
        const QJsonObject obj = value.toObject();
        INotificationSourceFilter f;
        f.source.id = obj.value(QStringLiteral("id")).toString();
        f.source.label = obj.value(QStringLiteral("label")).toString();
        f.filter = static_cast<NotificationsFilter>(obj.value(QStringLiteral("filter")).toInt());
        if (!f.source.id.isEmpty())
            m_model.setFilter(f);
    }
}

void NotificationService::persistFilters()
{
    if (!m_storage)
        return;
    const bool global = m_model.globalFilter() == NotificationsFilter::Error;
    m_storage->store(GLOBAL_FILTER_KEY, QJsonValue(global), storage::StorageScope::Application);

    QJsonArray arr;
    for (const auto &f : m_model.sourceFilters())
    {
        QJsonObject obj;
        obj.insert(QStringLiteral("id"), f.source.id);
        obj.insert(QStringLiteral("label"), f.source.label);
        obj.insert(QStringLiteral("filter"), static_cast<int>(f.filter));
        arr.append(obj);
    }
    QJsonObject root;
    root.insert(QStringLiteral("filters"), arr);
    m_storage->store(PER_SOURCE_FILTER_KEY, root, storage::StorageScope::Application);
}

void NotificationService::setFilter(NotificationsFilter filter)
{
    m_model.setFilter(filter);
    persistFilters();
}

void NotificationService::setFilter(const INotificationSourceFilter &filter)
{
    m_model.setFilter(filter);
    persistFilters();
}

NotificationsFilter NotificationService::getFilter(const INotificationSource *source) const
{
    if (source && !source->id.isEmpty())
        return m_model.filterFor(source->id);
    return m_model.globalFilter();
}

QList<INotificationSourceFilter> NotificationService::getFilters() const { return m_model.sourceFilters(); }

void NotificationService::removeFilter(const QString &sourceId)
{
    m_model.removeFilter(sourceId);
    persistFilters();
}

std::unique_ptr<base::IDisposable> NotificationService::onDidChangeFilter(std::function<void()> listener)
{
    return m_model.onDidChangeFilter(std::move(listener));
}

std::unique_ptr<INotificationHandle> NotificationService::notify(const INotification &notification)
{
    INotification item = notification;
    if (item.timestampMs == 0)
        item.timestampMs = QDateTime::currentMSecsSinceEpoch();

    // 对位基准 NotificationService.notify：filter 生效时非错误通知降为静默（priority）。
    const NotificationsFilter filter =
        item.sourceId.isEmpty() ? m_model.globalFilter() : m_model.filterFor(item.sourceId);
    if (filter == NotificationsFilter::Error && item.severity != Severity::Error)
        item.priority = NotificationPriority::Silent;

    Q_EMIT didNotify(item); // 本仓承载：对位 onDidAddNotification
    return m_model.addNotification(item);
}

std::unique_ptr<INotificationHandle> NotificationService::prompt(Severity severity, const QString &message,
                                                                 const QList<PromptChoice> &choices,
                                                                 const IPromptOptions &options)
{
    INotification n;
    n.severity = severity;
    n.message = message;
    // 对位基准 prompt：choices → primary（非 secondary）/secondary 行为。
    for (const auto &choice : choices)
    {
        INotificationChoice c;
        c.label = choice.label;
        c.run = choice.run;
        c.isSecondary = choice.isSecondary;
        c.keepOpen = choice.keepOpen;
        c.menu = choice.menu;
        if (c.isSecondary)
            n.actions.secondary.append(c);
        else
            n.actions.primary.append(c);
    }
    auto handle = m_model.addNotification(n);
    if (!options.onCancel)
    {
        // 有 onCancel 时：通知未选 choice 被关闭则回调（C++ 承载：订阅 close）。
    }
    else
    {
        // handle 关闭且未触发任何 choice 时回调——本仓简化为订阅 close 直接回调，
        // choice 的 run 由 UI 层调用；UI 层负责在 run 时避免重复触发（登记见 alignment）。
        handle->onDidClose(options.onCancel);
    }
    Q_EMIT didNotify(n);
    return handle;
}

std::unique_ptr<base::IDisposable> NotificationService::status(const QString &message,
                                                               const IStatusMessageOptions &options)
{
    auto handle = m_model.showStatusMessage(message, options);

    // 本仓承载：status 走独立方法但保留 didNotify（兼容既有订阅，source=status）。
    INotification n;
    n.severity = Severity::Info;
    n.message = message;
    n.source = QStringLiteral("status");
    n.timestampMs = QDateTime::currentMSecsSinceEpoch();
    Q_EMIT didNotify(n);

    return handle;
}

} // namespace nextpilot::plotscope::notification
