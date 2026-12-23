#pragma once

// Qwt 侧稳态叠加层：对齐 docs/design/plot-overlay-contract.md 的分层缓存契约。
// 稳态叠加层（书签 / A-B 测量 / 状态带）绘制进透明 QPixmap 缓存，仅当内容或视口变化时
// 才重建（脏标记位掩码 + 延迟重绘）；游标组（十字光标 / 读数 / 播放头 / 同步游标）
// 不进缓存，每帧实时画。诊断计数 overlayCacheRebuilds() 是性能不变量的测试锚点。

#include "StateColors.h"

#include <qwt_plot_item.h>

#include <QColor>
#include <QPixmap>
#include <QString>
#include <QVector>

class QPainter;
class QwtScaleMap;

namespace nextpilot::plotscope::qwtplot {

class QwtOverlayItem final : public QwtPlotItem
{
public:
    enum Layer : int
    {
        LayerStateBand = 1 << 0,
        LayerMarker = 1 << 1,
        LayerBookmark = 1 << 2,
        LayerABMeasure = 1 << 3,
        LayerAll = LayerStateBand | LayerMarker | LayerBookmark | LayerABMeasure,
    };

    QwtOverlayItem();
    ~QwtOverlayItem() override;

    void setColors(const QColor &ink, const QColor &cursor, const QColor &grid);
    void setBookmarks(const QVector<double> &times);
    void setABMarkers(double a, double b, bool visible);
    // 状态带：每行一条通道(状态)色带，画在绘图区顶部，内容变化置 LayerStateBand。
    void setStateRows(const QVector<StateRowMark> &rows);
    int stateRowCount() const { return m_stateRows.size(); }
    // 置脏并延迟到下一帧重建（不直接画）。
    void invalidate(int layers = LayerAll);
    int dirtyLayers() const { return m_dirtyLayers; }
    quint64 overlayCacheRebuilds() const { return m_rebuilds; }
    void resetCacheStats() { m_rebuilds = 0; }

    int rtti() const override { return QwtPlotItem::Rtti_PlotUserItem + 44; }
    void draw(QPainter *painter, const QwtScaleMap &xMap, const QwtScaleMap &yMap, const QRectF &rect) const override;
    QRectF boundingRect() const override { return QRectF(); }

private:
    void paintSteady(QPainter &painter, const QwtScaleMap &xMap, const QRectF &area) const;
    mutable QPixmap m_cache;
    mutable QString m_signature;
    mutable quint64 m_rebuilds = 0;
    mutable bool m_dirty = true;
    mutable int m_dirtyLayers = LayerAll;

    QColor m_ink = QColor(0x4f, 0xc3, 0xff);
    QColor m_cursor = QColor(0xff, 0x00, 0x80);
    QColor m_grid = QColor(0x30, 0x39, 0x46);
    QVector<StateRowMark> m_stateRows;
    QVector<double> m_bookmarks;
    double m_abA = 0.0;
    double m_abB = 0.0;
    bool m_abVisible = false;
};

} // namespace nextpilot::plotscope::qwtplot
