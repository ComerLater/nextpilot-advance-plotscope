#include "QwtSubplotPage.h"
#include "QwtSubplotWidget.h"

#include "DockAreaWidget.h"
#include "DockManager.h"
#include "DockWidget.h"

#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QLabel>
#include <QMimeData>
#include <QPoint>
#include <QVBoxLayout>

namespace nextpilot::plotscope::qwtplot {

QwtSubplotPage::QwtSubplotPage(QWidget *parent) : QWidget(parent)
{
    setAcceptDrops(true);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    m_dock = new ads::CDockManager(this);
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

ads::CDockWidget *QwtSubplotPage::addSubplot(const QString &id, const QString &title)
{
    if (Entry *existing = findEntry(id))
        return existing->dock;

    auto *dock = new ads::CDockWidget(m_dock, title.isEmpty() ? QStringLiteral("子图") : title);
    dock->setFeature(ads::CDockWidget::DockWidgetClosable, false);
    dock->setFeature(ads::CDockWidget::DockWidgetMovable, true);
    dock->setFeature(ads::CDockWidget::DockWidgetFloatable, true);

    auto *canvas = new QwtSubplotWidget(dock);
    canvas->applyColors(m_background, m_ink, m_gridInk, m_cursorInk);
    canvas->setTool(m_tool);
    canvas->setZoomAxisLock(m_zoomAxisLock);
    canvas->setLinkX(m_linkX);
    canvas->setGridVisible(m_gridVisible);
    canvas->setBoxVisible(m_boxVisible);
    canvas->setLegendVisible(m_legendVisible);
    canvas->setABMarkers(m_abA, m_abB, m_abVisible);
    canvas->setBookmarks(m_bookmarks);
    canvas->setDropAcceptor(m_dropAcceptor);
    canvas->setDropHandler(m_subplotDropHandler);
    dock->setWidget(canvas);

    connect(canvas, &QwtSubplotWidget::xRangeChanged, this,
            [this](double lo, double hi, QwtSubplotWidget *source) { onXRangeChanged(lo, hi, source); });
    connect(canvas, &QwtSubplotWidget::cursorMoved, this,
            [this](double x, QwtSubplotWidget *source) { onCursorMoved(x, source); });
    connect(canvas, &QwtSubplotWidget::legendContextMenu, this,
            [this, id](const QString &key, const QPoint &globalPos) { Q_EMIT legendContextMenu(id, key, globalPos); });

    if (!m_firstArea)
        m_firstArea = m_dock->addDockWidget(ads::CenterDockWidgetArea, dock);
    else
        m_dock->addDockWidget(ads::RightDockWidgetArea, dock, m_firstArea);

    m_entries.push_back({id, dock, canvas});
    updatePlaceholder();
    return dock;
}

bool QwtSubplotPage::removeSubplot(const QString &id)
{
    for (auto it = m_entries.begin(); it != m_entries.end(); ++it)
    {
        if (it->id == id)
        {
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
    // 内嵌 CDockManager 自带 ADS 默认 CSS（palette 渐变页签），与工作台 token 底色
    // 不同源；在浅色主题下会出现深灰底 + 深色字的低对比度标题栏。按画布底色推导
    // 页签前景并覆盖，保证 subplot 标题在深浅主题下都可读。
    static const QString kTabMarker = QStringLiteral("/* ps-qwt-subplot-tabs */");
    QString base = m_dock->styleSheet();
    const int marker = base.indexOf(kTabMarker);
    if (marker >= 0)
        base.truncate(marker);
    const bool lightBackground = background.lightness() > 128;
    const QString tabText = lightBackground ? QStringLiteral("#3a3a3a") : QStringLiteral("#d4d4d4");
    const QString tabMuted = lightBackground ? QStringLiteral("#6e6e6e") : QStringLiteral("#9aa0a6");
    const QString tabBorder = lightBackground ? QStringLiteral("#e2e2e2") : QStringLiteral("#30363d");
    m_dock->setStyleSheet(
        base + kTabMarker +
        QStringLiteral("ads--CDockWidgetTab { background: transparent; border: none; "
                       "border-right: 1px solid %3; padding: 0 6px; min-height: 24px; }"
                       "ads--CDockWidgetTab QLabel { color: %2; background: transparent; }"
                       "ads--CDockWidgetTab[activeTab=\"true\"] { background: transparent; "
                       "border-bottom: 2px solid %1; }"
                       "ads--CDockWidgetTab[activeTab=\"true\"] QLabel { color: %4; font-weight: 600; }")
            .arg(ink.name(), tabMuted, tabBorder, tabText));
    for (const Entry &e : m_entries)
        e.widget->applyColors(background, ink, grid, cursor);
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

void QwtSubplotPage::setPlaceholderText(const QString &text) { m_placeholder->setText(text); }

// 落在已有 subplot 内的拖放由该 subplot 自己的 DropHandler 处理；
// 页级 DropHandler 只负责落点在空白 dock 区的新建（PJ4：拖到空白建新图）。
QwtSubplotWidget *QwtSubplotPage::subplotAt(const QPoint &pos) const
{
    QWidget *w = childAt(pos);
    while (w && w != this)
    {
        if (auto *canvas = qobject_cast<QwtSubplotWidget *>(w))
            return canvas;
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
