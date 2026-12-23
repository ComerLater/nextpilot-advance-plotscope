#include "QwtSubplotPage.h"
#include "QwtSubplotToolbar.h"
#include "QwtSubplotWidget.h"

#include "DockAreaTitleBar.h"
#include "DockAreaWidget.h"
#include "DockComponentsFactory.h"
#include "DockManager.h"
#include "DockWidget.h"

#include <QBoxLayout>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QLabel>
#include <QMimeData>
#include <QPoint>
#include <QVBoxLayout>

namespace nextpilot::plotscope::qwtplot {

namespace {

// 与 PlotJuggler 4 一致：标题由每 subplot 的悬浮工具栏独占，ADS 内建标题栏一律隐藏，
// 避免「页签栏 + 标题栏 + 工具栏」三层重复以及 ADS 默认 CSS 带来的浅色主题低对比度。
class HiddenSubplotTitleBar : public ads::CDockAreaTitleBar
{
public:
    using ads::CDockAreaTitleBar::CDockAreaTitleBar;
    // 刻意绕过 ADS 的 setVisible 覆写（它会重新显示标题栏），直接按 QWidget 隐藏。
    void setVisible(bool) override
    {
        QWidget::setVisible(false); // NOLINT(bugprone-parent-virtual-call)
    }
};

class SubplotComponentsFactory : public ads::CDockComponentsFactory
{
public:
    ads::CDockAreaTitleBar *createDockAreaTitleBar(ads::CDockAreaWidget *area) const override
    {
        auto *bar = new HiddenSubplotTitleBar(area);
        bar->setVisible(false);
        return bar;
    }
};

} // namespace

QwtSubplotPage::QwtSubplotPage(QWidget *parent) : QWidget(parent)
{
    setAcceptDrops(true);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    m_dock = new ads::CDockManager(this);
    m_dock->setComponentsFactory(new SubplotComponentsFactory()); // NOLINT(bugprone-unhandled-exception-at-new)
    root->addWidget(m_dock, 1);

    m_placeholder = new QLabel(this);
    m_placeholder->setObjectName(QStringLiteral("qwtSubplotPlaceholder"));
    m_placeholder->setAlignment(Qt::AlignCenter);
    m_placeholder->setWordWrap(true);
    m_placeholder->setVisible(false);
    root->addWidget(m_placeholder, 1);
    updatePlaceholder();
}

QwtSubplotPage::~QwtSubplotPage() = default;

ads::CDockWidget *QwtSubplotPage::createEntry(const QString &id, const QString &title)
{
    const QString label = title.isEmpty() ? QStringLiteral("子图") : title;
    auto *dock = new ads::CDockWidget(m_dock, label);
    // ADS 默认用标题作 objectName 并据此持久化 dockState；改为稳定 id，
    // 这样内联重命名或同标题 subplot 都不会破坏布局还原。
    dock->setObjectName(id);
    dock->setFeature(ads::CDockWidget::DockWidgetClosable, false);
    dock->setFeature(ads::CDockWidget::DockWidgetMovable, true);
    dock->setFeature(ads::CDockWidget::DockWidgetFloatable, true);

    auto *subplot = new QwtSubplotWidget(dock);
    subplot->applyColors(m_background, m_ink, m_gridInk, m_cursorInk);
    subplot->setTool(m_tool);
    subplot->setZoomAxisLock(m_zoomAxisLock);
    subplot->setLinkX(m_linkX);
    subplot->setGridVisible(m_gridVisible);
    subplot->setBoxVisible(m_boxVisible);
    subplot->setLegendVisible(m_legendVisible);
    subplot->setABMarkers(m_abA, m_abB, m_abVisible);
    subplot->setBookmarks(m_bookmarks);
    subplot->setDropAcceptor(m_dropAcceptor);
    subplot->setDropHandler(m_subplotDropHandler);
    dock->setWidget(subplot);

    // 悬浮工具栏插在 dock 内容顶部（ADS 页签栏之下）：与 PlotJuggler 4 的 DockToolbar 一致。
    auto *toolbar = new QwtSubplotToolbar(dock);
    toolbar->setTitle(label);
    toolbar->applyColors(m_background, m_ink);
    if (auto *box = qobject_cast<QBoxLayout *>(dock->layout()))
        box->insertWidget(0, toolbar);

    connect(subplot, &QwtSubplotWidget::xRangeChanged, this,
            [this](double lo, double hi, QwtSubplotWidget *source) { onXRangeChanged(lo, hi, source); });
    connect(subplot, &QwtSubplotWidget::cursorMoved, this,
            [this](double x, QwtSubplotWidget *source) { onCursorMoved(x, source); });
    connect(subplot, &QwtSubplotWidget::legendContextMenu, this,
            [this, id](const QString &key, const QPoint &globalPos) { Q_EMIT legendContextMenu(id, key, globalPos); });
    connect(toolbar, &QwtSubplotToolbar::titleChanged, this, [this, id](const QString &next) {
        if (Entry *e = findEntry(id))
        {
            e->dock->setWindowTitle(next.isEmpty() ? QStringLiteral("子图") : next);
            Q_EMIT subplotTitleChanged(id, next);
        }
    });
    connect(toolbar, &QwtSubplotToolbar::splitRequested, this,
            [this, id](Qt::Orientation orientation) { splitSubplot(id, orientation); });
    connect(toolbar, &QwtSubplotToolbar::fullscreenRequested, this, [this, id] { toggleFullscreen(id); });
    connect(toolbar, &QwtSubplotToolbar::closeRequested, this, [this, id] {
        if (removeSubplot(id))
            Q_EMIT subplotCloseRequested(id);
    });

    m_entries.push_back({id, dock, subplot, toolbar});
    return dock;
}

ads::CDockWidget *QwtSubplotPage::addSubplot(const QString &id, const QString &title)
{
    if (Entry *existing = findEntry(id))
        return existing->dock;

    ads::CDockWidget *dock = createEntry(id, title);
    if (!m_firstArea)
        m_firstArea = m_dock->addDockWidget(ads::CenterDockWidgetArea, dock);
    else
        m_dock->addDockWidget(ads::RightDockWidgetArea, dock, m_firstArea);
    updatePlaceholder();
    return dock;
}

QString QwtSubplotPage::splitSubplot(const QString &id, Qt::Orientation orientation)
{
    // 全屏状态下拆分先退出全屏，避免插到折叠的布局树里破坏全屏快照（PJ4 同理）。
    exitFullscreen();
    const Entry *source = findEntry(id);
    if (!source || !source->dock->dockAreaWidget())
        return QString();

    const QString title = source->toolbar->title();
    ads::CDockAreaWidget *sourceArea = source->dock->dockAreaWidget();
    QString newId = m_subplotCreator ? m_subplotCreator(title) : QString();
    if (newId.isEmpty() || findEntry(newId))
        newId = QStringLiteral("split_%1").arg(++m_generatedIdSeq);

    // createEntry 会 push_back 使 m_entries 可能扩容，故不跨它持有 Entry* / sourceArea 之外的成员指针。
    ads::CDockWidget *created = createEntry(newId, title);
    const ads::DockWidgetArea area =
        (orientation == Qt::Horizontal) ? ads::RightDockWidgetArea : ads::BottomDockWidgetArea;
    ads::CDockAreaWidget *newArea = m_dock->addDockWidget(area, created, sourceArea);
    newArea->setAllowedAreas(ads::OuterDockAreas);
    if (!m_firstArea)
        m_firstArea = newArea;
    updatePlaceholder();
    Q_EMIT subplotSplit(id, newId);
    return newId;
}

void QwtSubplotPage::toggleFullscreen(const QString &id)
{
    if (!m_fullscreenDock.isNull())
    {
        exitFullscreen();
        return;
    }
    const Entry *target = findEntry(id);
    if (!target)
        return;
    m_hiddenByFullscreen.clear();
    for (ads::CDockWidget *other : m_dock->openedDockWidgets())
    {
        if (other == target->dock)
            continue;
        other->toggleView(false);
        m_hiddenByFullscreen.append(other);
    }
    m_fullscreenDock = target->dock;
    if (target->toolbar)
        target->toolbar->setFullscreen(true);
}

void QwtSubplotPage::exitFullscreen()
{
    const QPointer<ads::CDockWidget> maximized = m_fullscreenDock;
    const QVector<QPointer<ads::CDockWidget>> hidden = m_hiddenByFullscreen;
    m_fullscreenDock = nullptr;
    m_hiddenByFullscreen.clear();
    for (const QPointer<ads::CDockWidget> &dock : hidden)
        if (dock)
            dock->toggleView(true);
    for (const Entry &e : m_entries)
        if (e.toolbar && e.dock == maximized)
            e.toolbar->setFullscreen(false);
}

bool QwtSubplotPage::removeSubplot(const QString &id)
{
    for (auto it = m_entries.begin(); it != m_entries.end(); ++it)
    {
        if (it->id == id)
        {
            exitFullscreen();
            ads::CDockWidget *dock = it->dock;
            m_entries.erase(it);
            m_dock->removeDockWidget(dock); // 先从 manager 注销，再删除；直接 delete 会残留 dockWidgetsMap
            delete dock;
            if (m_firstArea && m_firstArea->dockWidgets().isEmpty())
                m_firstArea = nullptr;
            updatePlaceholder();
            return true;
        }
    }
    return false;
}

void QwtSubplotPage::clearSubplots()
{
    exitFullscreen();
    for (Entry &e : m_entries)
    {
        m_dock->removeDockWidget(e.dock);
        delete e.dock;
    }
    m_entries.clear();
    m_firstArea = nullptr;
    updatePlaceholder();
}

int QwtSubplotPage::subplotCount() const { return static_cast<int>(m_entries.size()); }

QVector<QwtSubplotWidget *> QwtSubplotPage::subplots() const
{
    QVector<QwtSubplotWidget *> out;
    out.reserve(static_cast<qsizetype>(m_entries.size()));
    for (const Entry &e : m_entries)
        out.append(e.widget);
    return out;
}

QwtSubplotWidget *QwtSubplotPage::subplotById(const QString &id) const
{
    if (const Entry *e = findEntry(id))
        return e->widget;
    return nullptr;
}

QString QwtSubplotPage::subplotIdOf(const QwtSubplotWidget *widget) const
{
    for (const Entry &e : m_entries)
        if (e.widget == widget)
            return e.id;
    return QString();
}

QString QwtSubplotPage::subplotIdAtGlobal(const QPoint &globalPos) const
{
    if (!rect().contains(mapFromGlobal(globalPos)))
        return QString();
    if (const QwtSubplotWidget *w = subplotAt(mapFromGlobal(globalPos)))
        return subplotIdOf(w);
    return QString();
}

QString QwtSubplotPage::activeSubplotId() const
{
    for (const Entry &e : m_entries)
        if (e.widget && e.widget->hasFocus())
            return e.id;
    return m_entries.empty() ? QString() : m_entries.front().id;
}

QByteArray QwtSubplotPage::saveDockState() const { return m_dock->saveState(); }

bool QwtSubplotPage::restoreDockState(const QByteArray &state)
{
    if (state.isEmpty())
        return false;
    return m_dock->restoreState(state);
}

void QwtSubplotPage::setLinkX(bool enabled)
{
    m_linkX = enabled;
    for (const Entry &e : m_entries)
        e.widget->setLinkX(enabled);
}

void QwtSubplotPage::setCursorSync(bool enabled)
{
    m_cursorSync = enabled;
    if (!enabled)
        for (const Entry &e : m_entries)
            e.widget->setSyncCursor(0.0, false);
}

void QwtSubplotPage::setPlayhead(double x, bool visible)
{
    for (const Entry &e : m_entries)
        e.widget->setPlayhead(x, visible);
}

void QwtSubplotPage::setAB(double a, double b, bool visible)
{
    m_abA = a;
    m_abB = b;
    m_abVisible = visible;
    for (const Entry &e : m_entries)
        e.widget->setABMarkers(a, b, visible);
}

void QwtSubplotPage::setBookmarks(const QVector<double> &times)
{
    m_bookmarks = times;
    for (const Entry &e : m_entries)
        e.widget->setBookmarks(times);
}

void QwtSubplotPage::applyColors(const QColor &background, const QColor &ink, const QColor &grid, const QColor &cursor)
{
    m_background = background;
    m_ink = ink;
    m_gridInk = grid;
    m_cursorInk = cursor;
    // ADS 内建标题栏已由 SubplotComponentsFactory 隐藏，标题统一由每 subplot 的
    // 悬浮工具栏承载，故只需把画布底色与前景色下发给工具栏和绘图控件。
    for (const Entry &e : m_entries)
    {
        e.widget->applyColors(background, ink, grid, cursor);
        if (e.toolbar)
            e.toolbar->applyColors(background, ink);
    }
}

void QwtSubplotPage::setTool(const QString &tool)
{
    m_tool = tool;
    for (const Entry &e : m_entries)
        e.widget->setTool(tool);
}

void QwtSubplotPage::setZoomAxisLock(char axis)
{
    m_zoomAxisLock = axis;
    for (const Entry &e : m_entries)
        e.widget->setZoomAxisLock(axis);
}

void QwtSubplotPage::setDisplayFlags(bool grid, bool box, bool legend)
{
    m_gridVisible = grid;
    m_boxVisible = box;
    m_legendVisible = legend;
    for (const Entry &e : m_entries)
    {
        e.widget->setGridVisible(grid);
        e.widget->setBoxVisible(box);
        e.widget->setLegendVisible(legend);
    }
}

void QwtSubplotPage::setViewState(const QByteArray &state)
{
    for (const Entry &e : m_entries)
        e.widget->restoreViewState(state);
}

void QwtSubplotPage::setSeriesInk(const QString &subplotId, const QString &key, const QColor &ink)
{
    if (QwtSubplotWidget *w = subplotById(subplotId))
        w->setSeriesInk(key, ink);
}

void QwtSubplotPage::setSubplotChart(const QString &subplotId, const QString &chartType, const QwtChartSpec &spec)
{
    if (QwtSubplotWidget *w = subplotById(subplotId))
        w->setChart(chartType, spec);
}

QString QwtSubplotPage::subplotChartType(const QString &subplotId) const
{
    if (QwtSubplotWidget *w = subplotById(subplotId))
        return w->chartType();
    return QString();
}

void QwtSubplotPage::setSubplotTitle(const QString &subplotId, const QString &title)
{
    if (const Entry *e = findEntry(subplotId))
    {
        const QString next = title.isEmpty() ? QStringLiteral("子图") : title;
        e->dock->setWindowTitle(next);
        if (e->toolbar)
            e->toolbar->setTitle(next);
    }
}

void QwtSubplotPage::setPlaceholderText(const QString &text) { m_placeholder->setText(text); }

// 落在已有 subplot 内的拖放由该 subplot 自己的 DropHandler 处理；
// 页级 DropHandler 只负责落点在空白 dock 区的新建（PJ4：拖到空白建新图）。
QwtSubplotWidget *QwtSubplotPage::subplotAt(const QPoint &pos) const
{
    QWidget *w = childAt(pos);
    while (w && w != this)
    {
        if (auto *subplot = qobject_cast<QwtSubplotWidget *>(w))
            return subplot;
        w = w->parentWidget();
    }
    return nullptr;
}

void QwtSubplotPage::dragEnterEvent(QDragEnterEvent *event)
{
    if (!subplotAt(event->position().toPoint()) && m_dropAcceptor && m_dropAcceptor(event->mimeData()))
    {
        event->acceptProposedAction();
        return;
    }
    event->ignore();
}

void QwtSubplotPage::dragMoveEvent(QDragMoveEvent *event)
{
    if (!subplotAt(event->position().toPoint()) && m_dropAcceptor && m_dropAcceptor(event->mimeData()))
        event->acceptProposedAction();
    else
        event->ignore();
}

void QwtSubplotPage::dropEvent(QDropEvent *event)
{
    if (!subplotAt(event->position().toPoint()) && m_dropHandler && m_dropAcceptor && m_dropAcceptor(event->mimeData()))
    {
        m_dropHandler(event->mimeData(), this);
        event->acceptProposedAction();
        return;
    }
    event->ignore();
}

QwtSubplotPage::Entry *QwtSubplotPage::findEntry(const QString &id)
{
    for (Entry &e : m_entries)
        if (e.id == id)
            return &e;
    return nullptr;
}

const QwtSubplotPage::Entry *QwtSubplotPage::findEntry(const QString &id) const
{
    for (const Entry &e : m_entries)
        if (e.id == id)
            return &e;
    return nullptr;
}

void QwtSubplotPage::onXRangeChanged(double lo, double hi, QwtSubplotWidget *source)
{
    if (!m_linkX || m_syncing)
        return;
    m_syncing = true;
    for (const Entry &e : m_entries)
        if (e.widget != source)
            e.widget->setXRange(lo, hi);
    m_syncing = false;
}

void QwtSubplotPage::onCursorMoved(double x, QwtSubplotWidget *source)
{
    if (!m_cursorSync || m_syncing)
        return;
    m_syncing = true;
    for (const Entry &e : m_entries)
        if (e.widget != source)
            e.widget->setSyncCursor(x, true);
    m_syncing = false;
}

void QwtSubplotPage::updatePlaceholder()
{
    m_dock->setVisible(!m_entries.empty());
    m_placeholder->setVisible(m_entries.empty());
}

} // namespace nextpilot::plotscope::qwtplot
