#include "parts/statusbar/statusbarPart.h"

#include "editor/browser/services/contribution.h"

#include <QLabel>
#include <QStatusBar>
#include <QWidget>

#include <algorithm>
#include <QStringList>

namespace nextpilot::plotscope::workbench {

StatusbarPart::StatusbarPart() : Part(QStringLiteral("workbench.statusbar")) {}

void StatusbarPart::attach(QStatusBar *bar)
{
    if (bar)
        m_bar = bar;
}

void StatusbarPart::watch(statusbar::StatusbarService *service)
{
    if (!service || !m_bar)
        return;
    m_service = service;
    // 连接以状态栏为上下文：窗口销毁时随它断开，不留悬空 lambda。
    QObject::connect(service, &statusbar::StatusbarService::statusSpecDeclared, m_bar,
                     [this](const workbench::IStatusbarEntry &spec) { declareItem(spec); });
    QObject::connect(service, &statusbar::StatusbarService::statusSpecRemoved, m_bar,
                     [this](const QString &id) { removeItem(id); });
    QObject::connect(service, &statusbar::StatusbarService::statusChanged, m_bar,
                     [this](const QString &id, const QString &text) {
                         if (QLabel *label = m_labels.value(id, nullptr))
                             label->setText(text);
                     });
    QObject::connect(service, &statusbar::StatusbarService::statusFlashed, m_bar,
                     [this](const QString &text) { showMessage(text); });
    // 装配前模块可能已声明（取决于 activate 顺序），补建一次。
    for (const workbench::IStatusbarEntry &spec : service->specs())
        declareItem(spec);
    relayout();
}

void StatusbarPart::declareItem(const workbench::IStatusbarEntry &spec)
{
    if (m_labels.contains(spec.id) || !m_bar || !specVisible(spec))
        return;
    QLabel *label = new QLabel(m_bar);
    label->setObjectName(QStringLiteral("status.item.%1").arg(spec.id));
    if (!spec.tooltip.isEmpty())
        label->setToolTip(spec.tooltip);
    label->setText(m_service ? m_service->text(spec.id) : QString());
    m_labels.insert(spec.id, label);
    relayout();
}

bool StatusbarPart::specVisible(const workbench::IStatusbarEntry &spec) const
{
    return spec.when.isEmpty() || !m_whenEvaluator || m_whenEvaluator(spec.when);
}

void StatusbarPart::refreshVisibility()
{
    if (!m_service || !m_bar)
        return;
    for (const workbench::IStatusbarEntry &spec : m_service->specs())
    {
        if (specVisible(spec))
            declareItem(spec);
        else
            removeItem(spec.id);
    }
    relayout();
}

void StatusbarPart::removeItem(const QString &id)
{
    QLabel *label = m_labels.take(id);
    if (!label)
        return;
    if (m_bar)
        m_bar->removeWidget(label);
    label->deleteLater();
    relayout();
}

void StatusbarPart::relayout()
{
    // 按 side 分组、priority 升序：左项普通部件（左侧），右项永久部件（右侧）。
    // 先移除全部再按序加回，项数很少（≈4），重建成本可忽略。
    if (!m_bar || !m_service)
        return;
    for (QLabel *label : m_labels)
        m_bar->removeWidget(label);
    QList<QLabel *> left;
    QList<QLabel *> right;
    for (const workbench::IStatusbarEntry &spec : m_service->specs())
    {
        if (!specVisible(spec))
            continue;
        QLabel *label = m_labels.value(spec.id, nullptr);
        if (!label)
            continue;
        (spec.side == workbench::StatusSide::Left ? left : right).append(label);
    }
    auto priorityOf = [this](const QLabel *label) {
        for (const workbench::IStatusbarEntry &s : m_service->specs())
            if (s.id == label->objectName().mid(QStringLiteral("status.item.").size()))
                return s.priority;
        return 0;
    };
    auto less = [&](QLabel *a, QLabel *b) { return priorityOf(a) < priorityOf(b); };
    std::sort(left.begin(), left.end(), less);
    std::sort(right.begin(), right.end(), less);
    for (QLabel *label : left)
        m_bar->addWidget(label, 1);
    for (QLabel *label : right)
        m_bar->addPermanentWidget(label, 0);
}

bool StatusbarPart::visible() const { return m_bar && m_bar->isVisible(); }

QRect StatusbarPart::rectIn(QWidget *window) const
{
    if (!m_bar || !window)
        return QRect();
    return QRect(m_bar->mapTo(window, QPoint(0, 0)), m_bar->size());
}

QWidget *StatusbarPart::createContent(QWidget *parent)
{
    Q_UNUSED(parent);
    return m_bar;
}

void StatusbarPart::showMessage(const QString &text, int timeoutMs)
{
    if (m_bar)
        m_bar->showMessage(text, timeoutMs);
}

void StatusbarPart::clearMessage()
{
    if (m_bar)
        m_bar->clearMessage();
}

void StatusbarPart::addWidget(QWidget *widget, int stretch)
{
    if (m_bar && widget)
        m_bar->addWidget(widget, stretch);
}

void StatusbarPart::addPermanentWidget(QWidget *widget, int stretch)
{
    if (m_bar && widget)
        m_bar->addPermanentWidget(widget, stretch);
}

void StatusbarPart::removeWidget(QWidget *widget)
{
    if (m_bar && widget)
        m_bar->removeWidget(widget);
}

} // namespace nextpilot::plotscope::workbench

namespace nextpilot::plotscope::statusbar {

StatusBarItem::StatusBarItem(const QString &itemId, StatusbarService *service)
    : QObject(service), id(itemId), m_service(service)
{
}

StatusbarService::StatusbarService(QObject *parent) : QObject(parent) {}

void StatusbarService::registerSpec(const workbench::IStatusbarEntry &spec)
{
    if (spec.id.isEmpty())
        return;
    if (m_specs.contains(spec.id))
        return; // 先声明者优先

    workbench::IStatusbarEntry s = spec;
    if (s.provider.isEmpty())
        s.provider = QStringLiteral("module");
    m_specs.insert(s.id, s);
    // 声明里给的 text 只作**初始文案**；此后运行态文案归本类，不再回写 spec。
    m_text.insert(s.id, s.text);
    Q_EMIT statusSpecDeclared(s);
}

QList<workbench::IStatusbarEntry> StatusbarService::specs() const
{
    QList<workbench::IStatusbarEntry> all;
    all.reserve(m_specs.size());
    for (auto it = m_specs.constBegin(); it != m_specs.constEnd(); ++it)
        all.append(it.value());
    // 同侧小 priority 靠前；同权重按 id 字典序，保证装配顺序不影响视觉。
    std::sort(all.begin(), all.end(), [](const workbench::IStatusbarEntry &a, const workbench::IStatusbarEntry &b) {
        if (a.side != b.side)
            return static_cast<int>(a.side) < static_cast<int>(b.side);
        if (a.priority != b.priority)
            return a.priority < b.priority;
        return a.id < b.id;
    });
    return all;
}

QList<workbench::IStatusbarEntry> StatusbarService::specsOf(workbench::StatusSide side) const
{
    QList<workbench::IStatusbarEntry> out;
    for (const workbench::IStatusbarEntry &s : specs())
        if (s.side == side)
            out.append(s);
    return out;
}

const workbench::IStatusbarEntry *StatusbarService::spec(const QString &id) const
{
    const auto it = m_specs.constFind(id);
    return it == m_specs.constEnd() ? nullptr : &it.value();
}

int StatusbarService::unregisterSpecsByProvider(const QString &provider)
{
    QStringList removedIds;
    for (auto it = m_specs.begin(); it != m_specs.end();)
    {
        if (it.value().provider != provider)
        {
            ++it;
            continue;
        }
        removedIds.append(it.key());
        m_text.remove(it.key());
        it = m_specs.erase(it);
    }
    for (const QString &id : removedIds)
        Q_EMIT statusSpecRemoved(id);
    return static_cast<int>(removedIds.size());
}

void StatusbarService::updateStatus(const QString &id, const QString &text)
{
    const auto sit = m_specs.constFind(id);
    if (sit == m_specs.constEnd())
        return; // 未声明忽略
    if (m_text.value(id) == text)
        return; // 未变不刷新
    m_text.insert(id, text);
    Q_EMIT statusChanged(id, text);
}

QString StatusbarService::text(const QString &id) const { return m_text.value(id); }

void StatusbarService::flash(const QString &text, int durationMs)
{
    if (text.isEmpty() || durationMs <= 0)
        return;
    Q_EMIT statusFlashed(text); // 时长交给工作台（QStatusBar 的 timeout 语义）
}

void StatusbarService::clear()
{
    QStringList removedIds;
    for (auto it = m_specs.constBegin(); it != m_specs.constEnd(); ++it)
        removedIds.append(it.key());
    m_specs.clear();
    m_text.clear();
    for (const QString &id : removedIds)
        Q_EMIT statusSpecRemoved(id);
    // 动态条目显示态同步复位（声明表已清）；句柄仍可再 show。
    for (auto *item : m_dynamicItems)
        item->m_visible = false;
}

StatusBarItem *StatusbarService::createStatusBarItem(workbench::StatusSide alignment, int priority)
{
    // id 自动生成（"dynamic.N"）：调用方不挑 id，避免动态条目撞声明键。
    const auto item = new StatusBarItem(QStringLiteral("dynamic.%1").arg(++m_dynamicCounter), this);
    item->alignment = alignment;
    item->priority = priority;
    m_dynamicItems.append(item);
    return item;
}

void StatusbarService::unregisterSpec(const QString &id)
{
    if (!m_specs.contains(id))
        return;
    m_specs.remove(id);
    m_text.remove(id);
    Q_EMIT statusSpecRemoved(id);
}

// ---- StatusBarItem 行为（vscode.StatusBarItem 对位，语义见头注释）----

void StatusBarItem::show()
{
    if (m_disposed || m_visible || !m_service)
        return;
    workbench::IStatusbarEntry spec;
    spec.id = id;
    spec.text = text;
    spec.tooltip = tooltip;
    spec.side = alignment;
    spec.priority = priority;
    if (!command.isEmpty())
        spec.commandId = command;
    m_service->registerSpec(spec); // 声明 + statusSpecDeclared + 初始文案入表
    m_visible = true;
}

void StatusBarItem::hide()
{
    if (m_disposed || !m_visible || !m_service)
        return;
    m_service->unregisterSpec(id);
    m_visible = false;
}

void StatusBarItem::dispose()
{
    if (m_disposed)
        return; // 幂等
    if (m_visible)
        hide();
    m_disposed = true;
    deleteLater(); // service 不再留句柄；QObject 父（service）保证析构顺序
}

void StatusBarItem::setText(const QString &t)
{
    text = t;
    if (m_visible && m_service)
        m_service->updateStatus(id, text);
}

void StatusBarItem::setTooltip(const QString &tip)
{
    tooltip = tip; // 声明期字段：show 后变更需 hide/show 生效（headless 无渲染面）
}

void StatusBarItem::setCommand(const QString &cmd)
{
    command = cmd; // 同上
}

} // namespace nextpilot::plotscope::statusbar
