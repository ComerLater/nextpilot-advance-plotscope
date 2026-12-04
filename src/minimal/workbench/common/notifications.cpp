#include "workbench/common/notifications.h"

namespace nextpilot::plotscope::workbench {

// ---------------- NotificationViewItemProgress ----------------

void NotificationViewItemProgress::infinite()
{
    m_infinite = true;
    m_active = true;
    fire();
}

void NotificationViewItemProgress::total(int value)
{
    m_total = value;
    m_active = true;
    fire();
}

void NotificationViewItemProgress::worked(int value)
{
    m_worked = value;
    m_active = true;
    fire();
}

void NotificationViewItemProgress::done()
{
    m_active = false;
    m_infinite = false;
    fire();
}

void NotificationViewItemProgress::fire()
{
    const auto listeners = m_listeners;
    for (const auto &entry : listeners)
        if (entry.second)
            entry.second();
}

std::unique_ptr<base::IDisposable> NotificationViewItemProgress::onChange(ProgressListener listener)
{
    if (!listener)
        return nullptr;
    const int token = m_token++;
    m_listeners.append({token, std::move(listener)});
    auto *listeners = &m_listeners;
    return base::toDisposable([listeners, token]() {
        for (int i = 0; i < listeners->size(); ++i)
            if (listeners->at(i).first == token)
            {
                listeners->removeAt(i);
                break;
            }
    });
}

// ---------------- NotificationViewItem ----------------

NotificationViewItem::NotificationViewItem(const notification::INotification &notification) : m_data(notification)
{
    // sticky 通知或带 primary 行为的错误通知默认不自动移除（对位基准 sticky 规则）。
    if (m_data.sticky || (m_data.severity == notification::Severity::Error && !m_data.actions.primary.isEmpty()))
        m_data.sticky = true;
}

void NotificationViewItem::expand()
{
    if (!m_expanded)
    {
        m_expanded = true;
        for (const auto &entry : m_expansionListeners)
            if (entry.second)
                entry.second();
    }
}

void NotificationViewItem::collapse()
{
    if (m_expanded)
    {
        m_expanded = false;
        for (const auto &entry : m_expansionListeners)
            if (entry.second)
                entry.second();
    }
}

void NotificationViewItem::toggle()
{
    if (m_expanded)
        collapse();
    else
        expand();
}

void NotificationViewItem::updateVisibility(bool visible)
{
    if (m_visible == visible)
        return;
    m_visible = visible;
    for (const auto &entry : m_visibilityListeners)
        if (entry.second)
            entry.second(visible);
}

void NotificationViewItem::updateSeverity(notification::Severity severity)
{
    if (m_data.severity == severity)
        return;
    m_data.severity = severity;
    for (const auto &entry : m_contentListeners)
        if (entry.second)
            entry.second(NotificationViewItemContentChangeKind::Severity);
}

void NotificationViewItem::updateMessage(const QString &message)
{
    if (m_data.message == message)
        return;
    m_data.message = message;
    for (const auto &entry : m_contentListeners)
        if (entry.second)
            entry.second(NotificationViewItemContentChangeKind::Message);
}

void NotificationViewItem::updateActions(const notification::INotificationActions &actions)
{
    m_data.actions = actions;
    for (const auto &entry : m_contentListeners)
        if (entry.second)
            entry.second(NotificationViewItemContentChangeKind::Actions);
}

std::unique_ptr<base::IDisposable> NotificationViewItem::onDidChangeExpansion(Listener l)
{
    if (!l)
        return nullptr;
    const int token = m_token++;
    m_expansionListeners.append({token, std::move(l)});
    auto *list = &m_expansionListeners;
    return base::toDisposable([list, token]() {
        for (int i = 0; i < list->size(); ++i)
            if (list->at(i).first == token)
            {
                list->removeAt(i);
                break;
            }
    });
}

std::unique_ptr<base::IDisposable> NotificationViewItem::onDidChangeVisibility(std::function<void(bool)> l)
{
    if (!l)
        return nullptr;
    const int token = m_token++;
    m_visibilityListeners.append({token, std::move(l)});
    auto *list = &m_visibilityListeners;
    return base::toDisposable([list, token]() {
        for (int i = 0; i < list->size(); ++i)
            if (list->at(i).first == token)
            {
                list->removeAt(i);
                break;
            }
    });
}

std::unique_ptr<base::IDisposable>
NotificationViewItem::onDidChangeContent(std::function<void(NotificationViewItemContentChangeKind)> l)
{
    if (!l)
        return nullptr;
    const int token = m_token++;
    m_contentListeners.append({token, std::move(l)});
    auto *list = &m_contentListeners;
    return base::toDisposable([list, token]() {
        for (int i = 0; i < list->size(); ++i)
            if (list->at(i).first == token)
            {
                list->removeAt(i);
                break;
            }
    });
}

std::unique_ptr<base::IDisposable> NotificationViewItem::onDidClose(Listener l)
{
    if (!l)
        return nullptr;
    const int token = m_token++;
    m_closeListeners.append({token, std::move(l)});
    auto *list = &m_closeListeners;
    return base::toDisposable([list, token]() {
        for (int i = 0; i < list->size(); ++i)
            if (list->at(i).first == token)
            {
                list->removeAt(i);
                break;
            }
    });
}

void NotificationViewItem::close()
{
    if (m_closed)
        return;
    m_closed = true;
    // 监听回调里会走到 NotificationsModel::removeNotification，它同步 delete this
    // （对位基准 close → model 移除）。因此先把监听表搬到栈上再逐个回调：
    // 若直接遍历成员 m_closeListeners，delete 之后循环还会读已析构的容器，
    // 就是 ASan 报的 heap-use-after-free（ps_platform_services 在 asan+ubsan 下必红）。
    auto listeners = std::move(m_closeListeners);
    m_closeListeners.clear();
    for (const auto &entry : listeners)
        if (entry.second)
            entry.second();
}

// ---------------- NotificationHandle ----------------

NotificationHandle::NotificationHandle(NotificationViewItem *item) : m_item(item) {}

notification::INotificationProgress &NotificationHandle::progress()
{
    static notification::NoOpProgress fallback;
    if (m_item)
        return m_item->progress();
    return fallback;
}

void NotificationHandle::updateSeverity(notification::Severity severity)
{
    if (m_item)
        m_item->updateSeverity(severity);
}

void NotificationHandle::updateMessage(const QString &message)
{
    if (m_item)
        m_item->updateMessage(message);
}

void NotificationHandle::updateActions(const notification::INotificationActions &actions)
{
    if (m_item)
        m_item->updateActions(actions);
}

void NotificationHandle::close()
{
    if (m_item)
        m_item->close();
}

bool NotificationHandle::visible() const { return m_item && m_item->visible(); }

std::unique_ptr<base::IDisposable> NotificationHandle::onDidClose(std::function<void()> listener)
{
    return m_item ? m_item->onDidClose(std::move(listener)) : nullptr;
}

std::unique_ptr<base::IDisposable> NotificationHandle::onDidChangeVisibility(std::function<void(bool)> listener)
{
    return m_item ? m_item->onDidChangeVisibility(std::move(listener)) : nullptr;
}

// ---------------- NotificationsModel ----------------

NotificationsModel::~NotificationsModel()
{
    for (auto *item : m_notifications)
        delete item;
    m_notifications.clear();
}

std::unique_ptr<base::IDisposable> NotificationsModel::onDidChangeNotification(ChangeListener listener)
{
    if (!listener)
        return nullptr;
    const int token = m_token++;
    m_changeListeners.append({token, std::move(listener)});
    auto *list = &m_changeListeners;
    return base::toDisposable([list, token]() {
        for (int i = 0; i < list->size(); ++i)
            if (list->at(i).first == token)
            {
                list->removeAt(i);
                break;
            }
    });
}

std::unique_ptr<base::IDisposable> NotificationsModel::onDidChangeFilter(FilterListener listener)
{
    if (!listener)
        return nullptr;
    const int token = m_token++;
    m_filterListeners.append({token, std::move(listener)});
    auto *list = &m_filterListeners;
    return base::toDisposable([list, token]() {
        for (int i = 0; i < list->size(); ++i)
            if (list->at(i).first == token)
            {
                list->removeAt(i);
                break;
            }
    });
}

std::unique_ptr<base::IDisposable> NotificationsModel::onDidChangeStatusMessage(std::function<void()> listener)
{
    if (!listener)
        return nullptr;
    const int token = m_token++;
    m_statusListeners.append({token, std::move(listener)});
    auto *list = &m_statusListeners;
    return base::toDisposable([list, token]() {
        for (int i = 0; i < list->size(); ++i)
            if (list->at(i).first == token)
            {
                list->removeAt(i);
                break;
            }
    });
}

void NotificationsModel::fireChange(const NotificationChangeEvent &event)
{
    const auto listeners = m_changeListeners;
    for (const auto &entry : listeners)
        if (entry.second)
            entry.second(event);
}

std::unique_ptr<notification::INotificationHandle>
NotificationsModel::addNotification(const notification::INotification &notification)
{
    auto *item = new NotificationViewItem(notification);
    m_notifications.append(item);

    // close 事件 → 从列表移除 + REMOVE 变更事件（对位基准 NotificationViewItem.close → model 移除）。
    const int index = m_notifications.size() - 1;
    item->onDidClose([this, item]() { removeNotification(item); });

    NotificationChangeEvent event;
    event.index = index;
    event.kind = NotificationChangeType::Add;
    event.item = item;
    fireChange(event);

    return std::make_unique<NotificationHandle>(item);
}

void NotificationsModel::removeNotification(NotificationViewItem *item)
{
    const int index = m_notifications.indexOf(item);
    if (index < 0)
        return;
    NotificationChangeEvent event;
    event.index = index;
    event.kind = NotificationChangeType::Remove;
    event.item = item;
    fireChange(event);
    m_notifications.removeAt(index);
    delete item;
}

std::unique_ptr<notification::IStatusHandle>
NotificationsModel::showStatusMessage(const QString &message, const notification::IStatusMessageOptions &options)
{
    m_statusMessage = std::make_unique<StatusMessageViewItem>();
    m_statusMessage->message = message;
    m_statusMessage->options = options;
    for (const auto &entry : m_statusListeners)
        if (entry.second)
            entry.second();
    // IStatusHandle.close → 清除当前状态消息。
    return std::make_unique<StatusMessageHandle>([this]() {
        if (m_statusMessage)
        {
            m_statusMessage.reset();
            for (const auto &entry : m_statusListeners)
                if (entry.second)
                    entry.second();
        }
    });
}

void NotificationsModel::setFilter(notification::NotificationsFilter global)
{
    m_globalFilter = global;
    for (const auto &entry : m_filterListeners)
        if (entry.second)
            entry.second();
}

void NotificationsModel::setFilter(const notification::INotificationSourceFilter &sourceFilter)
{
    for (auto &existing : m_sourceFilters)
        if (existing.source.id == sourceFilter.source.id)
        {
            existing = sourceFilter;
            for (const auto &entry : m_filterListeners)
                if (entry.second)
                    entry.second();
            return;
        }
    m_sourceFilters.append(sourceFilter);
    for (const auto &entry : m_filterListeners)
        if (entry.second)
            entry.second();
}

void NotificationsModel::removeFilter(const QString &sourceId)
{
    for (int i = 0; i < m_sourceFilters.size(); ++i)
        if (m_sourceFilters.at(i).source.id == sourceId)
        {
            m_sourceFilters.removeAt(i);
            for (const auto &entry : m_filterListeners)
                if (entry.second)
                    entry.second();
            return;
        }
}

notification::NotificationsFilter NotificationsModel::filterFor(const QString &sourceId) const
{
    for (const auto &entry : m_sourceFilters)
        if (entry.source.id == sourceId)
            return entry.filter;
    return m_globalFilter;
}

} // namespace nextpilot::plotscope::workbench
