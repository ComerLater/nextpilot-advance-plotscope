#include "QwtOverlayItem.h"

#include <qwt_plot.h>
#include <qwt_scale_map.h>

#include <QFontMetrics>
#include <QPainter>
#include <QPen>
#include <QStringList>

namespace nextpilot::plotscope::qwtplot {

QwtOverlayItem::QwtOverlayItem()
{
    setZ(900.0); // 稳态叠加层在曲线之上、游标组（1000+）之下
}

QwtOverlayItem::~QwtOverlayItem() = default;

void QwtOverlayItem::setColors(const QColor &ink, const QColor &cursor, const QColor &grid)
{
    m_ink = ink;
    m_cursor = cursor;
    m_grid = grid;
    invalidate(LayerAll);
}

void QwtOverlayItem::setBookmarks(const QVector<double> &times)
{
    m_bookmarks = times;
    invalidate(LayerBookmark);
}

void QwtOverlayItem::setABMarkers(double a, double b, bool visible)
{
    m_abA = a;
    m_abB = b;
    m_abVisible = visible;
    invalidate(LayerABMeasure);
}

void QwtOverlayItem::setStateRows(const QVector<StateRowMark> &rows)
{
    m_stateRows = rows;
    invalidate(LayerStateBand);
}

void QwtOverlayItem::invalidate(int layers)
{
    m_dirty = true;
    m_dirtyLayers |= layers;
    // 契约规则 1：置位即延迟重绘，不直接画（下一帧 draw 时统一重建缓存）。
    if (QwtPlot *p = plot())
        p->replot();
}

void QwtOverlayItem::draw(QPainter *painter, const QwtScaleMap &xMap, const QwtScaleMap &yMap, const QRectF &rect) const
{
    if (!painter || !rect.isValid() || rect.isEmpty())
        return;
    const QRect area = rect.toAlignedRect();
    const qreal dpr = painter->device() ? painter->device()->devicePixelRatioF() : 1.0;
    const QSize cacheSize(qMax(1, qRound(area.width() * dpr)), qMax(1, qRound(area.height() * dpr)));
    // 视口签名：x/y 比例尺或尺寸变化都必须重建稳态缓存（契约规则 4/5）。
    const QString signature = QStringList{QString::number(xMap.s1(), 'g', 17), QString::number(xMap.s2(), 'g', 17),
                                          QString::number(xMap.p1(), 'g', 17), QString::number(xMap.p2(), 'g', 17),
                                          QString::number(yMap.s1(), 'g', 17), QString::number(yMap.s2(), 'g', 17),
                                          QString::number(yMap.p1(), 'g', 17), QString::number(yMap.p2(), 'g', 17),
                                          QString::number(area.width()),       QString::number(area.height()),
                                          QString::number(dpr, 'g', 17)}
                                  .join(QLatin1Char('|'));
    if (m_dirty || m_cache.isNull() || m_signature != signature || m_cache.size() != cacheSize)
    {
        m_cache = QPixmap(cacheSize);
        m_cache.setDevicePixelRatio(dpr);
        m_cache.fill(Qt::transparent);
        QPainter cachePainter(&m_cache);
        cachePainter.setRenderHint(QPainter::Antialiasing, true);
        cachePainter.translate(-area.topLeft());
        paintSteady(cachePainter, xMap, area);
        cachePainter.end();
        m_dirty = false;
        m_dirtyLayers = 0;
        m_signature = signature;
        ++m_rebuilds; // 诊断锚点：游标移动不应增加该计数
    }
    painter->drawPixmap(area.topLeft(), m_cache);
}

void QwtOverlayItem::paintSteady(QPainter &painter, const QwtScaleMap &xMap, const QRectF &area) const
{
    // 状态带：每行一条通道，段按时间映射到横向，画在绘图区顶部。
    if (!m_stateRows.isEmpty())
    {
        constexpr double kBandH = 22.0;
        constexpr double kGap = 6.0;
        constexpr double kMinLabelPx = 24.0; // 段宽低于此不画状态名
        constexpr double kNameW = 90.0;      // 行名固定宽（超出省略）
        painter.save();
        painter.setRenderHint(QPainter::Antialiasing, false);
        QFont f = painter.font();
        f.setPointSizeF(qMax(7.0, f.pointSizeF()));
        painter.setFont(f);
        const QFontMetrics fm(f);
        double y = area.top() + 4.0;
        for (const StateRowMark &row : m_stateRows)
        {
            painter.setPen(m_ink);
            painter.drawText(QRectF(area.left(), y, kNameW, kBandH), Qt::AlignVCenter | Qt::AlignLeft,
                             fm.elidedText(row.channel, Qt::ElideMiddle, static_cast<int>(kNameW)));
            const double segLeft = area.left() + kNameW + 4.0;
            for (const StateBandMark &seg : row.segments)
            {
                const double x0 = xMap.transform(seg.tStart);
                const double x1 = xMap.transform(seg.tEnd);
                const double left = qMax(segLeft, x0);
                const double right = qMin(area.right(), x1);
                if (right - left < 1.0)
                    continue;
                const QColor col = seg.color.isValid() ? seg.color : stateColor(seg.label);
                const QRectF rect(left, y, right - left, kBandH);
                QColor fill = col;
                fill.setAlphaF(0.82); // 中饱和：段内黑/白字都可读
                painter.fillRect(rect, fill);
                painter.setPen(QPen(QColor(0, 0, 0, 90), 1.0));
                painter.drawRect(rect.adjusted(0, 0, -1, -1));
                if (rect.width() > kMinLabelPx && !seg.label.isEmpty())
                {
                    const int brightness = (col.red() * 299 + col.green() * 587 + col.blue() * 114) / 1000;
                    painter.setPen(brightness > 140 ? Qt::black : Qt::white);
                    painter.drawText(rect, Qt::AlignCenter,
                                     fm.elidedText(seg.label, Qt::ElideRight, static_cast<int>(rect.width() - 4)));
                }
            }
            y += kBandH + kGap;
        }
        painter.restore();
    }
    // 书签：竖向点线。
    for (const double t : m_bookmarks)
    {
        const double x = xMap.transform(t);
        if (x < area.left() || x > area.right())
            continue;
        painter.setPen(QPen(m_cursor, 1, Qt::DotLine));
        painter.drawLine(QPointF(x, area.top()), QPointF(x, area.bottom()));
    }
    // A-B 测量：两条虚线 + 半透明选区带。
    if (m_abVisible)
    {
        const double xa = xMap.transform(m_abA);
        const double xb = xMap.transform(m_abB);
        QRectF band(qMin(xa, xb), area.top(), qAbs(xb - xa), area.height());
        QColor fill = m_cursor;
        fill.setAlpha(28);
        painter.fillRect(band, fill);
        painter.setPen(QPen(m_cursor, 1, Qt::DashLine));
        painter.drawLine(QPointF(xa, area.top()), QPointF(xa, area.bottom()));
        painter.drawLine(QPointF(xb, area.top()), QPointF(xb, area.bottom()));
    }
    Q_UNUSED(m_ink)
    Q_UNUSED(m_grid)
}

} // namespace nextpilot::plotscope::qwtplot
