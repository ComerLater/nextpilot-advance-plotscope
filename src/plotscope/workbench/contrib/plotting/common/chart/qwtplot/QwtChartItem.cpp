#include "QwtChartItem.h"

#include <qwt_plot.h>
#include <qwt_scale_map.h>

#include <QFontMetrics>
#include <QPainter>
#include <QPainterPath>
#include <QPen>

#include <algorithm>
#include <cmath>
#include <limits>

namespace nextpilot::plotscope::qwtplot {
namespace {

constexpr double kPi = 3.14159265358979323846;

// 归一化到 [0,360)，航向是圆周量：360° 与 0° 同向。
double normalizeHeading(double deg)
{
    double h = std::fmod(deg, 360.0);
    if (h < 0.0)
        h += 360.0;
    return h;
}

} // namespace

bool isSpecialChartType(const QString &chartType)
{
    static const QStringList kSpecial = {
        QStringLiteral("traj3d"),    QStringLiteral("map"),       QStringLiteral("track"),
        QStringLiteral("bar"),       QStringLiteral("histogram"), QStringLiteral("fft"),
        QStringLiteral("surface3d"), QStringLiteral("waterfall"), QStringLiteral("horizon"),
        QStringLiteral("attitude"),  QStringLiteral("compass"),   QStringLiteral("gauge"),
    };
    return kSpecial.contains(chartType);
}

bool isChromeFreeChartType(const QString &chartType)
{
    // 特殊图表在画布内自绘参照系、刻度与标签，与 Qwt 坐标轴/网格会重叠，
    // 因此统一隐藏 Qwt 轴与网格（Qwt 只提供画布、绘制项、交互与截图机制）。
    return isSpecialChartType(chartType);
}

QwtChartItem::QwtChartItem()
{
    setZ(10.0);
    setRenderHint(QwtPlotItem::RenderAntialiased, true);
}

QwtChartItem::~QwtChartItem() = default;

void QwtChartItem::setSpec(const QwtChartSpec &spec)
{
    m_spec = spec;
    if (QwtPlot *p = plot())
        p->replot();
}

void QwtChartItem::applyColors(const QColor &ink, const QColor &accent, const QColor &labelInk)
{
    m_spec.ink = ink;
    m_spec.accent = accent;
    m_spec.labelInk = labelInk;
    if (QwtPlot *p = plot())
        p->replot();
}

QRectF QwtChartItem::boundingRect() const
{
    // 特殊图表自绘参照系与标签，不参与 Qwt 轴自动缩放。
    return QRectF();
}

void QwtChartItem::draw(QPainter *painter, const QwtScaleMap &xMap, const QwtScaleMap &yMap, const QRectF &rect) const
{
    if (!painter || !rect.isValid())
        return;
    const QString &chartType = m_spec.chartType;
    if (chartType == QLatin1String("bar"))
        drawBar(painter, rect);
    else if (chartType == QLatin1String("histogram"))
        drawHistogram(painter, rect);
    else if (chartType == QLatin1String("fft"))
        drawFft(painter, rect);
    else if (chartType == QLatin1String("map") || chartType == QLatin1String("track"))
        drawTrack(painter, rect);
    else if (chartType == QLatin1String("traj3d"))
        drawTrajectory3D(painter, rect);
    else if (chartType == QLatin1String("surface3d") || chartType == QLatin1String("waterfall"))
        drawWaterfall(painter, rect);
    else if (chartType == QLatin1String("horizon") || chartType == QLatin1String("attitude"))
        drawHorizon(painter, rect);
    else if (chartType == QLatin1String("compass"))
        drawCompass(painter, rect);
    else if (chartType == QLatin1String("gauge"))
        drawGauge(painter, rect);
    Q_UNUSED(xMap)
    Q_UNUSED(yMap)
}

void QwtChartItem::drawBar(QPainter *painter, const QRectF &rect) const
{
    // 柱状图：x 为类别序号（0..n-1），y 为柱高；走 Qwt 轴映射的坐标留待基类 draw 的 xMap/yMap。
    // 这里用 rect 直接定标是为了在无轴（boxVisible=false）时也有稳定呈现。
    const int n = m_spec.y.size();
    if (n == 0)
        return;
    double lo = 0.0;
    double hi = 0.0;
    for (const double v : m_spec.y)
        if (std::isfinite(v))
        {
            lo = std::min(lo, v);
            hi = std::max(hi, v);
        }
    if (hi - lo < 1e-9)
        hi = lo + 1.0;
    const double labelH = rect.height() * 0.18;
    const QRectF plot(rect.left(), rect.top(), rect.width(), rect.height() - labelH);
    const double baseline = plot.bottom() - (0.0 - lo) / (hi - lo) * plot.height();
    const double slot = plot.width() / n;
    const double barW = slot * 0.72;
    painter->setPen(Qt::NoPen);
    painter->setBrush(m_spec.accent);
    for (int i = 0; i < n; ++i)
    {
        const double v = m_spec.y.at(i);
        if (!std::isfinite(v))
            continue;
        const double yTop = plot.bottom() - (v - lo) / (hi - lo) * plot.height();
        painter->drawRect(QRectF(plot.left() + slot * i + (slot - barW) / 2.0, std::min(yTop, baseline), barW,
                                 std::abs(baseline - yTop)));
        if (i < m_spec.labels.size())
        {
            painter->setPen(m_spec.labelInk);
            painter->drawText(QRectF(plot.left() + slot * i, plot.bottom() + 2, slot, labelH - 2),
                              Qt::AlignCenter | Qt::TextWordWrap, m_spec.labels.at(i));
            painter->setPen(Qt::NoPen);
        }
    }
    painter->setPen(QPen(m_spec.ink, 1.0));
    painter->drawLine(QPointF(plot.left(), baseline), QPointF(plot.right(), baseline));
}

void QwtChartItem::drawHistogram(QPainter *painter, const QRectF &rect) const
{
    const int bins = std::clamp(m_spec.bins, 4, 512);
    double lo = std::numeric_limits<double>::infinity();
    double hi = -lo;
    for (const double y : m_spec.y)
        if (std::isfinite(y))
        {
            lo = std::min(lo, y);
            hi = std::max(hi, y);
        }
    if (!std::isfinite(lo))
        return;
    if (hi - lo < 1e-9)
        hi = lo + 1.0;
    QVector<int> counts(bins, 0);
    int maxCount = 0;
    for (const double y : m_spec.y)
        if (std::isfinite(y))
        {
            const int b = std::clamp(int((y - lo) / (hi - lo) * bins), 0, bins - 1);
            ++counts[b];
            maxCount = std::max(maxCount, counts[b]);
        }
    if (maxCount <= 0)
        return;
    const double labelH = rect.height() * 0.16;
    const QRectF plot(rect.left(), rect.top(), rect.width(), rect.height() - labelH);
    const double slot = plot.width() / bins;
    painter->setPen(Qt::NoPen);
    painter->setBrush(m_spec.accent);
    for (int i = 0; i < bins; ++i)
    {
        const double h = plot.height() * counts.at(i) / maxCount;
        painter->drawRect(QRectF(plot.left() + slot * i + 1, plot.bottom() - h, slot - 2, h));
    }
    painter->setPen(m_spec.labelInk);
    painter->drawText(QRectF(plot.left(), plot.bottom() + 2, plot.width() * 0.5, labelH - 2),
                      Qt::AlignLeft | Qt::AlignVCenter, QString::number(lo, 'g', 4));
    painter->drawText(QRectF(plot.right() - plot.width() * 0.5, plot.bottom() + 2, plot.width() * 0.5, labelH - 2),
                      Qt::AlignRight | Qt::AlignVCenter, QString::number(hi, 'g', 4));
}

void QwtChartItem::drawFft(QPainter *painter, const QRectF &rect) const
{
    // 去均值后做 DFT 幅度谱；超长序列等距抽样到 1024 点，避免 O(n^2) 卡顿。
    QVector<double> samples;
    for (const double v : m_spec.y)
        if (std::isfinite(v))
            samples.append(v);
    const int n = samples.size();
    if (n < 4)
        return;
    if (n > 1024)
    {
        QVector<double> reduced(1024);
        for (int i = 0; i < 1024; ++i)
            reduced[i] = samples[static_cast<qsizetype>(i) * n / 1024];
        samples = reduced;
    }
    const int m = samples.size();
    double mean = 0.0;
    for (const double v : samples)
        mean += v;
    mean /= m;
    for (double &v : samples)
        v -= mean;

    const int half = m / 2;
    QVector<double> amp(half, 0.0);
    double ampMax = 0.0;
    for (int k = 0; k < half; ++k)
    {
        double re = 0.0;
        double im = 0.0;
        for (int i = 0; i < m; ++i)
        {
            const double a = -2.0 * kPi * k * double(i) / double(m);
            re += samples.at(i) * std::cos(a);
            im += samples.at(i) * std::sin(a);
        }
        amp[k] = 2.0 * std::sqrt(re * re + im * im) / double(m);
        ampMax = std::max(ampMax, amp[k]);
    }
    if (ampMax <= 0.0)
        return;

    const double dt = m_spec.scalarC > 1e-12 ? m_spec.scalarC : 1.0;
    const double fMax = double(half) / std::max(1e-12, double(m) * dt);
    const double labelH = rect.height() * 0.16;
    const QRectF plot(rect.left(), rect.top(), rect.width(), rect.height() - labelH);
    QPolygonF poly;
    poly.reserve(half);
    for (int k = 0; k < half; ++k)
    {
        const double fx = plot.left() + plot.width() * k / std::max(1, half - 1);
        const double fy = plot.bottom() - plot.height() * amp.at(k) / ampMax;
        poly.append(QPointF(fx, fy));
    }
    painter->setPen(QPen(m_spec.accent, 1.2));
    painter->drawPolyline(poly);
    painter->setPen(m_spec.labelInk);
    painter->drawText(QRectF(plot.left(), plot.bottom() + 2, plot.width() * 0.5, labelH - 2),
                      Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("0"));
    painter->drawText(QRectF(plot.right() - plot.width() * 0.5, plot.bottom() + 2, plot.width() * 0.5, labelH - 2),
                      Qt::AlignRight | Qt::AlignVCenter, QStringLiteral("%1 Hz").arg(fMax, 0, 'g', 3));
}

void QwtChartItem::drawTrack(QPainter *painter, const QRectF &rect) const
{
    const QFontMetrics fm(painter->font());
    const int n = qMin(m_spec.x.size(), m_spec.y.size());
    if (n < 2)
    {
        painter->setPen(m_spec.ink);
        painter->drawText(rect, Qt::AlignCenter, QStringLiteral("经纬轨迹需要经度与纬度两条通道"));
        return;
    }
    double minLon = std::numeric_limits<double>::infinity();
    double maxLon = -minLon;
    double minLat = minLon;
    double maxLat = -minLon;
    for (int i = 0; i < n; ++i)
    {
        const double lon = m_spec.x.at(i);
        const double lat = m_spec.y.at(i);
        if (!std::isfinite(lon) || !std::isfinite(lat) || std::fabs(lat) > 90.0 || std::fabs(lon) > 180.0)
            continue;
        minLon = std::min(minLon, lon);
        maxLon = std::max(maxLon, lon);
        minLat = std::min(minLat, lat);
        maxLat = std::max(maxLat, lat);
    }
    if (!std::isfinite(minLon) || (minLon == maxLon && minLat == maxLat))
    {
        minLon -= 1e-5;
        maxLon += 1e-5;
        minLat -= 1e-5;
        maxLat += 1e-5;
    }
    const double padLon = std::max((maxLon - minLon) * 0.08, 1e-6);
    const double padLat = std::max((maxLat - minLat) * 0.08, 1e-6);
    const QRectF plot = rect.adjusted(44, fm.height() + 6, -6, -fm.height() - 6);
    const double loLon = minLon - padLon;
    const double hiLon = maxLon + padLon;
    const double loLat = minLat - padLat;
    const double hiLat = maxLat + padLat;
    const auto xOf = [&](double lon) { return plot.left() + plot.width() * (lon - loLon) / (hiLon - loLon); };
    const auto yOf = [&](double lat) { return plot.bottom() - plot.height() * (lat - loLat) / (hiLat - loLat); };

    const QString probe = QString::number(hiLon, 'f', 4);
    const double labelW = fm.horizontalAdvance(probe);
    const double usable = std::max(1.0, plot.width() - labelW);
    const int nDiv = std::clamp(static_cast<int>(usable / (labelW * 1.5 + 10.0)), 1, 4);
    painter->setPen(QPen(m_spec.ink, 1.0));
    for (int i = 0; i <= nDiv; ++i)
    {
        const double x = plot.left() + plot.width() * i / nDiv;
        const double y = plot.top() + plot.height() * i / nDiv;
        painter->drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));
        painter->drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
        painter->setPen(m_spec.labelInk);
        const QString lonText = QString::number(loLon + (hiLon - loLon) * i / nDiv, 'f', 4);
        const double lonW = fm.horizontalAdvance(lonText);
        const double lonX = (i == 0) ? plot.left() : (i == nDiv) ? plot.right() - lonW : x - lonW / 2.0;
        painter->drawText(QPointF(lonX, plot.bottom() + fm.ascent() + 2), lonText);
        const double labelY = std::clamp(y, plot.top() + fm.height() / 2.0, plot.bottom() - fm.height() / 2.0);
        painter->drawText(QRectF(plot.left() - 42, labelY - fm.height() / 2.0, 38, fm.height()),
                          Qt::AlignRight | Qt::AlignVCenter,
                          QString::number(hiLat - (hiLat - loLat) * i / nDiv, 'f', 4));
        painter->setPen(QPen(m_spec.ink, 1.0));
    }
    QPolygonF poly;
    int drawn = 0;
    for (int i = 0; i < n; ++i)
    {
        const double lon = m_spec.x.at(i);
        const double lat = m_spec.y.at(i);
        if (!std::isfinite(lon) || !std::isfinite(lat) || std::fabs(lat) > 90.0 || std::fabs(lon) > 180.0)
            continue;
        poly.push_back(QPointF(xOf(lon), yOf(lat)));
        ++drawn;
    }
    if (drawn < 2)
        return;
    painter->save();
    painter->setClipRect(plot.adjusted(-1, -1, 1, 1));
    painter->setPen(QPen(m_spec.accent, 1.6));
    painter->drawPolyline(poly);
    painter->restore();
    painter->setPen(Qt::NoPen);
    painter->setBrush(m_spec.accent);
    painter->drawEllipse(poly.first(), 4.0, 4.0);
    painter->setBrush(m_spec.ink);
    painter->drawEllipse(poly.last(), 4.0, 4.0);
    painter->setPen(m_spec.ink);
    painter->drawText(QRectF(rect.left(), rect.top(), rect.width(), fm.height()), Qt::AlignLeft | Qt::AlignVCenter,
                      QStringLiteral("%1 点").arg(drawn));
}

void QwtChartItem::drawTrajectory3D(QPainter *painter, const QRectF &rect) const
{
    const QFontMetrics fm(painter->font());
    const int n = qMin(m_spec.x.size(), m_spec.y.size());
    if (n < 2)
    {
        painter->setPen(m_spec.ink);
        painter->drawText(rect, Qt::AlignCenter, QStringLiteral("3D 轨迹：至少两条通道（X/Y）"));
        return;
    }
    double cx = 0.0;
    double cy = 0.0;
    double cz = 0.0;
    int cnt = 0;
    const bool hasZ = m_spec.z.size() == m_spec.x.size();
    for (int i = 0; i < n; ++i)
    {
        const double x = m_spec.x.at(i);
        const double y = m_spec.y.at(i);
        const double z = hasZ ? m_spec.z.at(i) : 0.0;
        if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z))
            continue;
        cx += x;
        cy += y;
        cz += z;
        ++cnt;
    }
    if (!cnt)
        return;
    cx /= cnt;
    cy /= cnt;
    cz /= cnt;
    double span = 1e-9;
    for (int i = 0; i < n; ++i)
    {
        const double x = m_spec.x.at(i);
        const double y = m_spec.y.at(i);
        const double z = hasZ ? m_spec.z.at(i) : 0.0;
        if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z))
            continue;
        span = std::max(span, std::max(std::fabs(x - cx), std::max(std::fabs(y - cy), std::fabs(z - cz))));
    }
    const double scale = std::min(rect.width(), rect.height()) * 0.62 / span / 2.0;
    const auto prj = [&](double x, double y, double z) {
        const double dx = (x - cx) * scale;
        const double dy = (y - cy) * scale;
        const double dz = (z - cz) * scale;
        return QPointF(rect.center().x() + (dx - dy) * 0.72, rect.center().y() + dz * 0.9 - (dx + dy) * 0.22);
    };
    painter->setPen(QPen(m_spec.ink, 1.0));
    const QPointF o = prj(cx - span, cy - span, cz - span);
    painter->drawLine(o, prj(cx + span, cy - span, cz - span));
    painter->drawLine(o, prj(cx - span, cy + span, cz - span));
    painter->drawLine(o, prj(cx - span, cy - span, cz + span));
    QPolygonF poly;
    poly.reserve(n);
    for (int i = 0; i < n; ++i)
    {
        const double x = m_spec.x.at(i);
        const double y = m_spec.y.at(i);
        const double z = hasZ ? m_spec.z.at(i) : 0.0;
        if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z))
            continue;
        poly.push_back(prj(x, y, z));
    }
    if (poly.size() < 2)
        return;
    painter->save();
    painter->setClipRect(rect);
    painter->setPen(QPen(m_spec.accent, 1.6));
    painter->drawPolyline(poly);
    painter->setBrush(m_spec.accent);
    painter->setPen(Qt::NoPen);
    painter->drawEllipse(poly.first(), 3.0, 3.0);
    painter->restore();
    painter->setPen(m_spec.ink);
    painter->drawText(QPointF(rect.left(), rect.top() + fm.ascent()),
                      QStringLiteral("X %1  Y %2  Z %3")
                          .arg(m_spec.labels.size() > 0 ? m_spec.labels.at(0) : QStringLiteral("x"),
                               m_spec.labels.size() > 1 ? m_spec.labels.at(1) : QStringLiteral("y"),
                               m_spec.labels.size() > 2 ? m_spec.labels.at(2) : QStringLiteral("-")));
}

void QwtChartItem::drawWaterfall(QPainter *painter, const QRectF &rect) const
{
    const QFontMetrics fm(painter->font());
    const int count = m_spec.rows.size();
    if (count < 1)
    {
        painter->setPen(m_spec.ink);
        painter->drawText(rect, Qt::AlignCenter, QStringLiteral("瀑布图需要一条或多条可见曲线"));
        return;
    }
    double lo = std::numeric_limits<double>::infinity();
    double hi = -lo;
    double xLo = lo;
    double xHi = hi;
    bool any = false;
    for (const QVector<double> &row : m_spec.rows)
    {
        const int n = qMin(m_spec.x.size(), row.size());
        for (int i = 0; i < n; ++i)
        {
            const double v = row.at(i);
            const double x = m_spec.x.at(i);
            if (!std::isfinite(v) || !std::isfinite(x))
                continue;
            any = true;
            lo = std::min(lo, v);
            hi = std::max(hi, v);
            xLo = std::min(xLo, x);
            xHi = std::max(xHi, x);
        }
    }
    if (!any)
        return;
    const double pad = (hi - lo) * 0.1 + 1e-9;
    lo -= pad;
    hi += pad;
    if (xHi - xLo < 1e-12)
        xHi = xLo + 1.0;
    const double zStep = std::min(10.0, rect.height() * 0.4 / std::max(1, count));
    const double w = rect.width() * 0.72;
    const double h = rect.height() * 0.55;
    const double x0 = rect.left() + 4;
    const double yBase = rect.bottom() - 8;
    painter->setPen(QPen(m_spec.ink, 1.0));
    painter->drawLine(QPointF(x0, yBase), QPointF(x0 + w, yBase));
    painter->drawLine(QPointF(x0, yBase), QPointF(x0, yBase - h));
    for (int k = count - 1; k >= 0; --k)
    {
        const QVector<double> &row = m_spec.rows.at(k);
        const int n = qMin(m_spec.x.size(), row.size());
        const double z = (count - 1 - k) * zStep * 0.5;
        QPolygonF poly;
        poly.reserve(n);
        for (int i = 0; i < n; ++i)
        {
            const double v = row.at(i);
            const double x = m_spec.x.at(i);
            if (!std::isfinite(v) || !std::isfinite(x))
                continue;
            const double t = (x - xLo) / (xHi - xLo);
            poly.push_back(QPointF(x0 + w * t + z, yBase - h * (v - lo) / (hi - lo) + z));
        }
        if (poly.size() < 2)
            continue;
        QColor c = m_spec.accent;
        c.setHsvF(std::fmod(k / 4.0, 1.0), 0.7, 0.9, (110 + 145 * (k + 1) / std::max(1, count)) / 255.0);
        painter->setPen(QPen(c, 1.2));
        painter->drawPolyline(poly);
    }
    painter->setPen(m_spec.labelInk);
    painter->drawText(QPointF(rect.left(), rect.top() + fm.ascent()), QStringLiteral("瀑布 · %1 条").arg(count));
}

void QwtChartItem::drawHorizon(QPainter *painter, const QRectF &rect) const
{
    const QFontMetrics fm(painter->font());
    const double textRow = fm.height() + 2.0;
    const double radius = std::min(rect.width(), rect.height() - textRow) * 0.5;
    if (radius <= 2.0)
        return;
    const QPointF c(rect.center().x(), rect.top() + radius);
    painter->save();
    painter->translate(c);
    painter->rotate(-m_spec.scalarA);
    QPainterPath circle;
    circle.addEllipse(QPointF(0.0, 0.0), radius, radius);
    painter->setClipPath(circle);
    painter->setPen(Qt::NoPen);
    const double horizon = -std::clamp(m_spec.scalarB, -90.0, 90.0) * (radius / 45.0);
    painter->setBrush(QColor(0x3b, 0x82, 0xc4));
    painter->drawRect(QRectF(-radius, -radius * 2.0 + horizon, radius * 2.0, radius * 2.0));
    painter->setBrush(QColor(0x8b, 0x5a, 0x33));
    painter->drawRect(QRectF(-radius, horizon, radius * 2.0, radius * 2.0));
    painter->setPen(QPen(m_spec.labelInk, 1.2));
    painter->drawLine(QPointF(-radius, horizon), QPointF(radius, horizon));
    painter->restore();
    painter->setPen(QPen(m_spec.accent, 1.6));
    painter->drawEllipse(c, radius, radius);
    painter->setPen(QPen(m_spec.accent, 2.0));
    painter->drawLine(QPointF(c.x() - radius * 0.45, c.y()), QPointF(c.x() + radius * 0.45, c.y()));
    painter->drawLine(QPointF(c.x() - radius * 0.06, c.y()), QPointF(c.x() + radius * 0.06, c.y()));
    painter->drawLine(QPointF(c.x(), c.y() + radius * 0.10), QPointF(c.x(), c.y() + radius * 0.20));
    painter->setPen(m_spec.labelInk);
    painter->drawText(
        QRectF(rect.left(), c.y() + radius + 4, rect.width(), fm.height()), Qt::AlignCenter,
        QStringLiteral("roll %1°   pitch %2°").arg(m_spec.scalarA, 0, 'f', 1).arg(m_spec.scalarB, 0, 'f', 1));
}

void QwtChartItem::drawCompass(QPainter *painter, const QRectF &rect) const
{
    const QFontMetrics fm(painter->font());
    const double textRow = fm.height() + 2.0;
    const double radius = std::min(rect.width(), rect.height() - textRow) * 0.5;
    if (radius <= 6.0)
        return;
    const double heading = normalizeHeading(m_spec.scalarA);
    const QPointF c(rect.center().x(), rect.top() + radius);
    painter->setPen(QPen(m_spec.ink, 1.0));
    painter->drawEllipse(c, radius, radius);
    for (int i = 0; i < 12; ++i)
    {
        const double a = i * 30.0 * kPi / 180.0;
        const bool north = (i == 0);
        const double inner = radius - (north ? 12.0 : 6.0);
        painter->setPen(QPen(north ? m_spec.accent : m_spec.ink, north ? 1.6 : 1.0));
        painter->drawLine(c + QPointF(std::sin(a) * inner, -std::cos(a) * inner),
                          c + QPointF(std::sin(a) * radius, -std::cos(a) * radius));
    }
    const double a = heading * kPi / 180.0;
    painter->setPen(QPen(m_spec.accent, 2.2));
    painter->drawLine(c, c + QPointF(std::sin(a) * radius * 0.72, -std::cos(a) * radius * 0.72));
    painter->setPen(QPen(m_spec.ink, 1.6));
    painter->drawLine(c, c - QPointF(std::sin(a) * radius * 0.22, -std::cos(a) * radius * 0.22));
    painter->setPen(m_spec.labelInk);
    painter->drawText(QRectF(rect.left(), c.y() + radius + 4, rect.width(), fm.height()), Qt::AlignCenter,
                      QStringLiteral("HDG %1°").arg(heading, 0, 'f', 1));
}

void QwtChartItem::drawGauge(QPainter *painter, const QRectF &rect) const
{
    const QFontMetrics fm(painter->font());
    const double textRow = fm.height() + 2.0;
    const double radius = std::min(rect.width(), rect.height() - textRow) * 0.5;
    if (radius <= 6.0)
        return;
    const QPointF c(rect.center().x(), rect.top() + radius);
    const QRectF arcRect(c.x() - radius, c.y() - radius, radius * 2, radius * 2);
    const double lo = m_spec.scalarB;
    double hi = m_spec.scalarC;
    if (hi - lo < 1e-12)
        hi = lo + 1.0;
    painter->setPen(QPen(m_spec.ink, 2.0));
    painter->drawArc(arcRect, 225 * 16, -270 * 16);
    const bool hasValue = std::isfinite(m_spec.scalarA);
    const double frac = hasValue ? std::clamp((m_spec.scalarA - lo) / (hi - lo), 0.0, 1.0) : 0.0;
    painter->setPen(QPen(m_spec.accent, 4.0));
    painter->drawArc(arcRect, 225 * 16, static_cast<int>(-270.0 * frac * 16));
    const double a = (225.0 - 270.0 * frac) * kPi / 180.0;
    painter->setPen(QPen(m_spec.accent, 2.0));
    painter->drawLine(c, c + QPointF(std::cos(a) * radius * 0.86, -std::sin(a) * radius * 0.86));
    painter->setPen(m_spec.labelInk);
    painter->drawText(QRectF(c.x() - rect.width() / 2.0, c.y() + radius * 0.34, rect.width(), fm.height()),
                      Qt::AlignCenter, hasValue ? QString::number(m_spec.scalarA, 'g', 5) : QStringLiteral("--"));
    painter->drawText(QRectF(rect.left(), c.y() + radius + 4, rect.width(), fm.height()), Qt::AlignCenter,
                      m_spec.title.isEmpty()
                          ? QStringLiteral("%1 ~ %2").arg(lo, 0, 'g', 3).arg(hi, 0, 'g', 3)
                          : QStringLiteral("%1  %2 ~ %3").arg(m_spec.title).arg(lo, 0, 'g', 3).arg(hi, 0, 'g', 3));
}

} // namespace nextpilot::plotscope::qwtplot
