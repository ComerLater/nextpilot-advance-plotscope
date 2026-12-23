#include "QwtSubplotWidget.h"

#include <qwt_axis.h>
#include <qwt_interval.h>
#include <qwt_legend.h>
#include <qwt_legend_data.h>
#include <qwt_plot_magnifier.h>
#include <qwt_plot_canvas.h>
#include <qwt_plot_curve.h>
#include <qwt_plot_grid.h>
#include <qwt_plot_marker.h>
#include <qwt_plot_panner.h>
#include <qwt_plot_picker.h>
#include <qwt_plot_axis_zoomer.h>
#include <qwt_picker_machine.h>
#include <qwt_series_data.h>
#include <qwt_symbol.h>
#include <qwt_text.h>

#include <QDataStream>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QEvent>
#include <QFrame>
#include <QMouseEvent>
#include <QMimeData>
#include <QPen>

namespace nextpilot::plotscope::qwtplot {
namespace {

// 滚轮缩放支持按住 X / Y 键锁定单轴（PJ4 交互）：按当前锁定态临时关掉另一个轴。
class AxisLockMagnifier final : public QwtPlotMagnifier
{
public:
    explicit AxisLockMagnifier(QWidget *canvas, const char &lock) : QwtPlotMagnifier(canvas), m_lock(lock) {}

    void rescale(double factor) override
    {
        const bool xEnabled = isAxisEnabled(QwtAxis::XBottom);
        const bool yEnabled = isAxisEnabled(QwtAxis::YLeft);
        if (m_lock == 'x')
            setAxisEnabled(QwtAxis::YLeft, false);
        else if (m_lock == 'y')
            setAxisEnabled(QwtAxis::XBottom, false);
        QwtPlotMagnifier::rescale(factor);
        setAxisEnabled(QwtAxis::XBottom, xEnabled);
        setAxisEnabled(QwtAxis::YLeft, yEnabled);
    }

private:
    const char &m_lock;
};

// PlotJuggler 4 式十字光标读数：在 picker 自带十字橡皮筋上叠加逐曲线插值读数浮层。
// 只依赖注入的 readout 回调，不反向认识曲线集合或业务模型。
class CurveTrackerPicker final : public QwtPlotPicker
{
public:
    using Readout = std::function<QString(double)>;
    explicit CurveTrackerPicker(QWidget *canvas, Readout readout)
        : QwtPlotPicker(QwtAxis::XBottom, QwtAxis::YLeft, QwtPicker::CrossRubberBand, QwtPicker::AlwaysOn, canvas),
          m_readout(std::move(readout))
    {
    }

protected:
    QwtText trackerText(const QPoint &pos) const override
    {
        const QPointF plotPos = invTransform(pos);
        const QString html = m_readout ? m_readout(plotPos.x()) : QString();
        if (html.isEmpty())
            return QwtPlotPicker::trackerText(pos);
        return QwtText(html, QwtText::RichText);
    }

private:
    Readout m_readout;
};

} // namespace

QwtSubplotWidget::QwtSubplotWidget(QWidget *parent) : QwtPlot(parent)
{
    setAutoReplot(false);
    auto *canvas = new QwtPlotCanvas(this);
    canvas->setFocusPolicy(Qt::StrongFocus);
    setCanvas(canvas);
    enableAxis(QwtAxis::YLeft, true);
    enableAxis(QwtAxis::XBottom, true);

    m_grid = new QwtPlotGrid;
    m_grid->attach(this);
    m_grid->enableX(true);
    m_grid->enableY(true);

    m_legend = new QwtLegend;
    m_legend->setDefaultItemMode(QwtLegendData::Checkable);
    if (QWidget *contents = m_legend->contentsWidget())
        contents->installEventFilter(this);
    insertLegend(m_legend, QwtPlot::BottomLegend);
    connect(m_legend, &QwtLegend::checked, this,
            [this](const QVariant &itemInfo, bool on) { onLegendChecked(itemInfo, on); });

    // 框选放大（左键拖框）与平移（左键拖动）按工具态互斥启用。
    m_zoomer = new QwtPlotAxisZoomer(QwtAxis::XBottom, QwtAxis::YLeft, canvas);
    m_zoomer->setRubberBand(QwtPicker::RectRubberBand);
    m_zoomer->setTrackerMode(QwtPicker::ActiveOnly);
    connect(m_zoomer, &QwtPlotAxisZoomer::zoomed, this, [this](const QRectF &rect) { onZoomed(rect); });

    m_panner = new QwtPlotPanner(canvas);
    m_panner->setMouseButton(Qt::LeftButton);
    connect(m_panner, &QwtPlotPanner::moved, this, [this](const QPoint &) { emitXRange(); });

    // 游标拾取：十字橡皮筋 + 逐曲线读数浮层；移动时上报 x 用于跨 subplot 同步。
    m_picker = new CurveTrackerPicker(canvas, [this](double x) { return trackerText(x); });
    m_picker->setStateMachine(new QwtPickerTrackerMachine);
    connect(m_picker, &QwtPlotPicker::moved, this, [this](const QPointF &pos) { onPickerMoved(pos); });

    m_magnifier = new AxisLockMagnifier(canvas, m_zoomAxisLock);
    m_magnifier->setWheelFactor(0.8);

    m_syncCursor = new QwtPlotMarker;
    m_syncCursor->setLineStyle(QwtPlotMarker::VLine);
    m_syncCursor->setVisible(false);
    m_syncCursor->setZ(1000.0);
    m_syncCursor->attach(this);

    m_playhead = new QwtPlotMarker;
    m_playhead->setLineStyle(QwtPlotMarker::VLine);
    m_playhead->setVisible(false);
    m_playhead->setZ(1001.0);
    m_playhead->attach(this);

    m_overlay = new QwtOverlayItem;
    m_overlay->attach(this);

    setAcceptDrops(true);
    setTool(QStringLiteral("pan"));
    applyColors(QColor(0x10, 0x16, 0x1c), m_ink, m_gridInk, m_cursorInk);
}

QwtSubplotWidget::~QwtSubplotWidget() = default;

bool QwtSubplotWidget::setSeries(const QString &key, const QVector<double> &x, const QVector<double> &y,
                                 SeriesStyle style, const QColor &ink)
{
    if (key.isEmpty() || x.isEmpty() || x.size() != y.size())
        return false;

    // 同 key 覆盖：先在既有曲线上原地换数据/样式，避免重建图例项。
    for (Series &s : m_series)
    {
        if (s.key == key)
        {
            s.style = style;
            s.ink = ink.isValid() ? ink : m_ink;
            s.count = x.size();
            s.curve->setSamples(x, y);
            applySeriesStyle(s);
            replot();
            return true;
        }
    }

    Series s;
    s.key = key;
    s.style = style;
    s.ink = ink.isValid() ? ink : m_ink;
    s.count = x.size();
    s.curve = new QwtPlotCurve(key);
    s.curve->setSamples(x, y);
    applySeriesStyle(s);
    s.curve->attach(this);
    m_series.push_back(s);
    replot();
    updateLegend();
    return true;
}

bool QwtSubplotWidget::removeSeries(const QString &key)
{
    for (int i = 0; i < m_series.size(); ++i)
    {
        if (m_series.at(i).key == key)
        {
            delete m_series.at(i).curve; // detach 由 QwtPlotItem 析构完成
            m_series.removeAt(i);
            replot();
            updateLegend();
            return true;
        }
    }
    return false;
}

void QwtSubplotWidget::clearSeries()
{
    for (Series &s : m_series)
        delete s.curve;
    m_series.clear();
    replot();
    updateLegend();
}

int QwtSubplotWidget::seriesCount() const { return m_series.size(); }

QStringList QwtSubplotWidget::seriesKeys() const
{
    QStringList keys;
    for (const Series &s : m_series)
        keys.append(s.key);
    return keys;
}

int QwtSubplotWidget::seriesSize(const QString &key) const
{
    for (const Series &s : m_series)
        if (s.key == key)
            return s.count;
    return 0;
}

bool QwtSubplotWidget::seriesVisible(const QString &key) const
{
    for (const Series &s : m_series)
        if (s.key == key)
            return s.visible;
    return false;
}

void QwtSubplotWidget::setSeriesVisible(const QString &key, bool visible)
{
    for (Series &s : m_series)
    {
        if (s.key == key)
        {
            s.visible = visible;
            s.curve->setVisible(visible);
            replot();
            updateLegend();
            return;
        }
    }
}

void QwtSubplotWidget::setSeriesInk(const QString &key, const QColor &ink)
{
    if (!ink.isValid())
        return;
    for (Series &s : m_series)
    {
        if (s.key == key)
        {
            s.ink = ink;
            s.curve->setPen(QPen(ink, 1.5));
            if (s.style == SeriesStyle::Scatter)
                s.curve->setSymbol(new QwtSymbol(QwtSymbol::Ellipse, QBrush(ink), QPen(ink), QSize(5, 5)));
            replot();
            updateLegend();
            return;
        }
    }
}

bool QwtSubplotWidget::eventFilter(QObject *watched, QEvent *event)
{
    // 图例项右键：向上找到 QwtLegend 登记的 label，反查 itemInfo → QwtPlotItem → Series key。
    if (event->type() == QEvent::MouseButtonPress && m_legend && m_legend->contentsWidget())
    {
        const auto *me = static_cast<QMouseEvent *>(event);
        if (me->button() == Qt::RightButton)
        {
            for (QWidget *w = qobject_cast<QWidget *>(watched); w && w != m_legend; w = w->parentWidget())
            {
                const QVariant info = m_legend->itemInfo(w);
                if (!info.isValid())
                    continue;
                QwtPlotItem *item = infoToItem(info);
                for (const Series &s : m_series)
                    if (s.curve == item)
                    {
                        Q_EMIT legendContextMenu(s.key, me->globalPosition().toPoint());
                        return true;
                    }
            }
        }
    }
    return QwtPlot::eventFilter(watched, event);
}

void QwtSubplotWidget::setChart(const QString &chartType, const QwtChartSpec &spec)
{
    if (!isSpecialChartType(chartType))
    {
        if (m_chart)
        {
            delete m_chart; // QwtPlotItem 析构自动 detach
            m_chart = nullptr;
        }
        clearSeries();
        updateChrome();
        replot();
        return;
    }
    if (!m_chart)
        m_chart = new QwtChartItem;
    QwtChartSpec themed = spec;
    themed.chartType = chartType;
    themed.ink = m_ink;
    themed.accent = spec.accent.isValid() ? spec.accent : m_ink;
    themed.labelInk = spec.labelInk.isValid()
                          ? spec.labelInk
                          : (m_chart->spec().labelInk.isValid() ? m_chart->spec().labelInk : QColor(0x8a, 0x94, 0xa0));
    // 曲线集合与特殊图表互斥，避免旧曲线残留进场。
    clearSeries();
    m_chart->setSpec(themed);
    m_chart->attach(this);
    updateChrome();
    replot();
}

QString QwtSubplotWidget::chartType() const { return m_chart ? m_chart->spec().chartType : QString(); }

const QwtChartSpec *QwtSubplotWidget::chartSpec() const { return m_chart ? &m_chart->spec() : nullptr; }

void QwtSubplotWidget::updateChrome()
{
    const bool special = (m_chart != nullptr);
    const bool axisOn = !special && m_boxVisible;
    enableAxis(QwtAxis::YLeft, axisOn);
    enableAxis(QwtAxis::XBottom, axisOn);
    if (auto *c = qobject_cast<QFrame *>(canvas()))
        c->setFrameShape(axisOn ? QFrame::Box : QFrame::NoFrame);
    m_grid->setVisible(!special && m_gridVisible);
    // QwtPlot::updateLayout 每次都会把非空图例重新 show 并按它占位，
    // 因此关图例/特殊图表不能只 setVisible(false)：要清空图例项让布局收回高度；
    // 重新打开时按需从当前 Legend 项重建，避免"开关只翻状态、画布留空白带"。
    const bool wantLegend = !special && m_legendVisible;
    if (!wantLegend)
    {
        if (!m_legend->isEmpty())
        {
            for (const QwtPlotItem *item : itemList())
                m_legend->updateLegend(itemToInfo(const_cast<QwtPlotItem *>(item)), {});
        }
        m_legend->setVisible(false);
    }
    else
    {
        m_legend->setVisible(true);
        if (m_legend->isEmpty())
            QwtPlot::updateLegend();
    }
    replot();
}

void QwtSubplotWidget::setSubplotTitle(const QString &title) { setTitle(title); }

void QwtSubplotWidget::setGridVisible(bool visible)
{
    m_gridVisible = visible;
    updateChrome();
}

bool QwtSubplotWidget::gridVisible() const { return m_grid->isVisible(); }

void QwtSubplotWidget::setLegendVisible(bool visible)
{
    m_legendVisible = visible;
    updateChrome();
}

bool QwtSubplotWidget::legendVisible() const { return m_legendVisible; }

void QwtSubplotWidget::setBoxVisible(bool visible)
{
    m_boxVisible = visible;
    updateChrome();
}

bool QwtSubplotWidget::boxVisible() const { return isAxisVisible(QwtAxis::XBottom); }

void QwtSubplotWidget::applyColors(const QColor &background, const QColor &ink, const QColor &grid,
                                   const QColor &cursor)
{
    m_ink = ink;
    m_gridInk = grid;
    m_cursorInk = cursor;
    setCanvasBackground(background);
    m_grid->setPen(QPen(grid, 1));
    m_syncCursor->setLinePen(QPen(cursor, 1, Qt::DashLine));
    m_playhead->setLinePen(QPen(ink, 1));
    m_overlay->setColors(ink, cursor, grid);
    for (Series &s : m_series)
    {
        if (!s.ink.isValid())
            s.ink = ink;
        s.curve->setPen(QPen(s.ink, 1.5));
    }
    if (m_chart)
    {
        const QColor labelInk = background.lightness() > 128 ? QColor(0x55, 0x55, 0x55) : QColor(0x9a, 0xa0, 0xaa);
        m_chart->applyColors(grid, ink, labelInk);
    }
    replot();
}

void QwtSubplotWidget::setXRange(double lo, double hi)
{
    if (!(hi > lo))
        return;
    m_updating = true;
    setAxisScale(QwtAxis::XBottom, lo, hi);
    replot();
    m_updating = false;
    emitXRange(); // link X：程序化改 X 视口也同步到同页其余 subplot（page 用 m_syncing 抑制回环）
}

void QwtSubplotWidget::setYRange(double lo, double hi)
{
    if (!(hi > lo))
        return;
    m_updating = true;
    setAxisAutoScale(QwtAxis::YLeft, false);
    setAxisScale(QwtAxis::YLeft, lo, hi);
    replot();
    m_updating = false;
}

QRectF QwtSubplotWidget::viewRect() const
{
    const QwtInterval x = axisInterval(QwtAxis::XBottom);
    const QwtInterval y = axisInterval(QwtAxis::YLeft);
    return QRectF(x.minValue(), y.minValue(), x.maxValue() - x.minValue(), y.maxValue() - y.minValue());
}

void QwtSubplotWidget::autoScale()
{
    m_updating = true;
    setAxisAutoScale(QwtAxis::XBottom);
    setAxisAutoScale(QwtAxis::YLeft);
    replot();
    m_updating = false;
    recordViewBaseline();
    emitXRange();
}

void QwtSubplotWidget::zoomIn() { m_magnifier->rescale(0.8); }

void QwtSubplotWidget::zoomOut() { m_magnifier->rescale(1.25); }

void QwtSubplotWidget::zoomToBaseline()
{
    m_zoomer->zoom(0);
    emitXRange();
}

void QwtSubplotWidget::recordViewBaseline()
{
    m_baseline = viewRect();
    if (m_baseline.isValid())
        m_zoomer->setZoomBase(m_baseline);
}

void QwtSubplotWidget::setTool(const QString &tool)
{
    m_tool = tool;
    const bool pan = (tool == QStringLiteral("pan"));
    const bool zoomInMode = (tool == QStringLiteral("zoomIn"));
    m_panner->setEnabled(pan);
    m_zoomer->setEnabled(zoomInMode);
    if (auto *c = canvas())
        c->setCursor(pan ? Qt::OpenHandCursor : (zoomInMode ? Qt::CrossCursor : Qt::ArrowCursor));
}

void QwtSubplotWidget::setSyncCursor(double x, bool visible)
{
    m_syncCursor->setXValue(x);
    m_syncCursor->setVisible(visible);
    replot();
}

void QwtSubplotWidget::setPlayhead(double x, bool visible)
{
    m_playhead->setXValue(x);
    m_playhead->setVisible(visible);
    replot();
}

void QwtSubplotWidget::setABMarkers(double a, double b, bool visible)
{
    // 稳态叠加层：只置脏、不直接画；下一帧合成时统一重建缓存。
    m_overlay->setABMarkers(a, b, visible);
}

void QwtSubplotWidget::setBookmarks(const QVector<double> &times) { m_overlay->setBookmarks(times); }

void QwtSubplotWidget::setStateBands(const QVector<StateRowMark> &rows)
{
    if (m_overlay)
        m_overlay->setStateRows(rows);
}

int QwtSubplotWidget::stateRowCount() const { return m_overlay ? m_overlay->stateRowCount() : 0; }

quint64 QwtSubplotWidget::overlayCacheRebuilds() const { return m_overlay ? m_overlay->overlayCacheRebuilds() : 0; }

void QwtSubplotWidget::resetOverlayCacheStats()
{
    if (m_overlay)
        m_overlay->resetCacheStats();
}

QByteArray QwtSubplotWidget::saveViewState() const
{
    QByteArray bytes;
    QDataStream out(&bytes, QIODevice::WriteOnly);
    const QRectF r = viewRect();
    out << r.left() << r.right() << r.top() << r.bottom();
    return bytes;
}

bool QwtSubplotWidget::restoreViewState(const QByteArray &state)
{
    QDataStream in(state);
    double lo = 0.0;
    double hi = 0.0;
    double ylo = 0.0;
    double yhi = 0.0;
    in >> lo >> hi >> ylo >> yhi;
    if (in.status() != QDataStream::Ok || !(hi > lo) || !(yhi > ylo))
        return false;
    setXRange(lo, hi);
    setYRange(ylo, yhi);
    return true;
}

void QwtSubplotWidget::dragEnterEvent(QDragEnterEvent *event)
{
    if (m_dropAcceptor && m_dropAcceptor(event->mimeData()))
    {
        event->acceptProposedAction();
        return;
    }
    event->ignore();
}

void QwtSubplotWidget::dragMoveEvent(QDragMoveEvent *event)
{
    if (m_dropAcceptor && m_dropAcceptor(event->mimeData()))
        event->acceptProposedAction();
    else
        event->ignore();
}

void QwtSubplotWidget::dropEvent(QDropEvent *event)
{
    if (m_dropHandler && m_dropAcceptor && m_dropAcceptor(event->mimeData()))
    {
        m_dropHandler(event->mimeData(), this);
        event->acceptProposedAction();
        return;
    }
    event->ignore();
}

void QwtSubplotWidget::applySeriesStyle(Series &s)
{
    s.curve->setPen(QPen(s.ink, 1.5));
    switch (s.style)
    {
        case SeriesStyle::Lines:
            s.curve->setStyle(QwtPlotCurve::Lines);
            s.curve->setSymbol(nullptr);
            break;
        case SeriesStyle::Scatter:
            s.curve->setStyle(QwtPlotCurve::Dots);
            s.curve->setSymbol(new QwtSymbol(QwtSymbol::Ellipse, QBrush(s.ink), QPen(s.ink), QSize(5, 5)));
            break;
        case SeriesStyle::Steps:
            s.curve->setStyle(QwtPlotCurve::Steps);
            s.curve->setSymbol(nullptr);
            break;
        case SeriesStyle::Sticks:
            s.curve->setStyle(QwtPlotCurve::Sticks);
            s.curve->setSymbol(nullptr);
            break;
    }
}

void QwtSubplotWidget::onLegendChecked(const QVariant &itemInfo, bool on)
{
    QwtPlotItem *item = infoToItem(itemInfo);
    if (!item)
        return;
    for (Series &s : m_series)
    {
        if (s.curve == item)
        {
            s.visible = on;
            s.curve->setVisible(on);
            replot();
            Q_EMIT legendToggled(s.key, on);
            return;
        }
    }
}

// 在游标 x 处对每条可见曲线做分段线性插值，组装富文本读数浮层。
// x 超出采样范围时不外推（与 PlotJuggler 4 读数行为一致）。
QString QwtSubplotWidget::trackerText(double x) const
{
    QString html = QStringLiteral("<table cellspacing='0' cellpadding='1'>");
    int shown = 0;
    for (const Series &s : m_series)
    {
        if (!s.visible || !s.curve || s.count <= 0)
            continue;
        const QwtSeriesData<QPointF> *data = s.curve->data();
        if (!data || data->size() == 0)
            continue;
        const size_t n = data->size();
        const QPointF first = data->sample(0);
        const QPointF last = data->sample(n - 1);
        if (x < first.x() || x > last.x())
            continue;
        double value = last.y();
        if (x <= first.x())
            value = first.y();
        else if (n > 1)
        {
            size_t lo = 0;
            size_t hi = n - 1;
            while (hi - lo > 1)
            {
                const size_t mid = lo + (hi - lo) / 2;
                if (data->sample(mid).x() <= x)
                    lo = mid;
                else
                    hi = mid;
            }
            const QPointF a = data->sample(lo);
            const QPointF b = data->sample(hi);
            const double dx = b.x() - a.x();
            value = qAbs(dx) > 1e-12 ? a.y() + (b.y() - a.y()) * (x - a.x()) / dx : b.y();
        }
        html += QStringLiteral("<tr><td style='color:%1'>%2</td><td style='color:%1; padding-left:8px;'>%3</td></tr>")
                    .arg(s.ink.name(), s.key.toHtmlEscaped(), QString::number(value, 'g', 6));
        ++shown;
    }
    html += QStringLiteral("</table>");
    return shown > 0 ? html : QString();
}

void QwtSubplotWidget::onPickerMoved(const QPointF &pos)
{
    if (m_updating)
        return;
    Q_EMIT cursorMoved(pos.x(), this);
}

void QwtSubplotWidget::onZoomed(const QRectF &) { emitXRange(); }

void QwtSubplotWidget::emitXRange()
{
    if (m_updating || !m_linkX)
        return;
    const QwtInterval x = axisInterval(QwtAxis::XBottom);
    Q_EMIT xRangeChanged(x.minValue(), x.maxValue(), this);
}

} // namespace nextpilot::plotscope::qwtplot
