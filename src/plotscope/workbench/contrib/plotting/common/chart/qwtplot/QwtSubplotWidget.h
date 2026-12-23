#pragma once

// 单个 subplot 的 Qwt 承载控件：负责一块画布内的曲线绘制与坐标交互。
// 多 subplot 的容器/拖拽/布局由 ADS 承担（见 QwtSubplotPage），本类不认识 ADS。
// 机制库纯净：不认识主题、数据集与 MIME 类型，颜色/拖放由宿主注入。

#include <qwt_plot.h>

#include "QwtChartItem.h"
#include "QwtOverlayItem.h"

#include <QByteArray>
#include <QColor>
#include <QPointF>
#include <QRectF>
#include <QString>
#include <QVector>

#include <functional>

class QMimeData;
class QDragEnterEvent;
class QDragMoveEvent;
class QDropEvent;
class QwtPlotCurve;
class QwtPlotGrid;
class QwtLegend;
class QwtPlotMarker;
class QwtPlotAxisZoomer;
class QwtPlotPanner;
class QwtPlotPicker;
class QwtPlotMagnifier;

namespace nextpilot::plotscope::qwtplot {

// 单条曲线的呈现方式：折线（时序/XY）、散点（无连线）、阶梯、竖线。
enum class SeriesStyle
{
    Lines,
    Scatter,
    Steps,
    Sticks
};

// 单个 subplot 画布。Qwt 只负责本画布内的绘制与交互；
// 页级 link X、跨画布游标同步由 QwtSubplotPage 依据本类发出的信号编排。
class QwtSubplotWidget : public QwtPlot
{
    Q_OBJECT
public:
    explicit QwtSubplotWidget(QWidget *parent = nullptr);
    ~QwtSubplotWidget() override;

    // 曲线集合：按 key 覆盖/删除，空白 subplot 允许无曲线。
    // x/y 长度不等或为空时返回 false；Qwt 持有数据副本，调用方可安全释放入参。
    bool setSeries(const QString &key, const QVector<double> &x, const QVector<double> &y, SeriesStyle style,
                   const QColor &ink);
    bool removeSeries(const QString &key);
    void clearSeries();
    int seriesCount() const;
    QStringList seriesKeys() const;
    int seriesSize(const QString &key) const;
    bool seriesVisible(const QString &key) const;
    void setSeriesVisible(const QString &key, bool visible);
    // 单条曲线改色（图例项右键改色），不改样式与可见性。
    void setSeriesInk(const QString &key, const QColor &ink);

    // 特殊图表（bar/histogram/fft/traj3d/map/surface3d/horizon/compass/gauge）：
    // 挂载单条 QwtChartItem 自绘参照系与标签，并自动收起 Qwt 轴/网格/图例避免重叠；
    // chartType 为空则卸载、恢复曲线坐标系。
    void setChart(const QString &chartType, const QwtChartSpec &spec);
    QString chartType() const;
    const QwtChartSpec *chartSpec() const;

    // 标题与显示开关
    void setSubplotTitle(const QString &title);
    void setGridVisible(bool visible);
    bool gridVisible() const;
    void setLegendVisible(bool visible);
    bool legendVisible() const;
    void setBoxVisible(bool visible);
    bool boxVisible() const;

    // 主题色（只收实色，不反查主题服务）
    void applyColors(const QColor &background, const QColor &ink, const QColor &grid, const QColor &cursor);

    // 视口：link X 时 page 监听 xRangeChanged 并回写到其余画布，source 用于排除自身。
    void setXRange(double lo, double hi);
    void setYRange(double lo, double hi);
    QRectF viewRect() const;
    void autoScale();
    void zoomIn();
    void zoomOut();
    void zoomToBaseline(); // 回到 zoom stack 底部（首次全量范围）
    void recordViewBaseline();

    // 工具态（pan / zoomIn / zoomOut）：PJ4 式鼠标交互切换。
    void setTool(const QString &tool);
    QString tool() const { return m_tool; }
    // 按住 X/Y 键滚轮只缩放对应轴（PJ4 交互）；由 page 转发应用级按键态。
    void setZoomAxisLock(char axis) { m_zoomAxisLock = axis; }

    // 跨 subplot 游标同步：本画布游标移动发 cursorMoved，其余画布调 setSyncCursor 画竖线。
    void setSyncCursor(double x, bool visible);
    // 游标 x 处逐曲线读数（富文本浮层，含曲线名与插值 y 值）；无可见曲线时返回空串。
    QString trackerText(double x) const;
    void setPlayhead(double x, bool visible);
    void setABMarkers(double a, double b, bool visible);
    void setBookmarks(const QVector<double> &times);
    // 状态视图色带（稳态叠加层 LayerStateBand）：每行一条通道，画在绘图区顶部。
    void setStateBands(const QVector<StateRowMark> &rows);
    void clearStateBands() { setStateBands({}); }
    int stateRowCount() const;
    // overlay 分层缓存诊断：稳态叠加层重建次数（游标移动不应增加）。
    quint64 overlayCacheRebuilds() const;
    void resetOverlayCacheStats();

    // 视图状态存档：x/y 区间（相对秒轴，单位与数据一致）。
    QByteArray saveViewState() const;
    bool restoreViewState(const QByteArray &state);

    void setLinkX(bool enabled) { m_linkX = enabled; }
    bool linkX() const { return m_linkX; }

    // 拖放接收端：宿主注入 MIME 判定与落地回调，库本身不硬编码任何 MIME 常量。
    using DropAcceptor = std::function<bool(const QMimeData *)>;
    using DropHandler = std::function<void(const QMimeData *, QwtSubplotWidget *)>;
    void setDropAcceptor(DropAcceptor acceptor) { m_dropAcceptor = std::move(acceptor); }
    void setDropHandler(DropHandler handler) { m_dropHandler = std::move(handler); }

Q_SIGNALS:
    void xRangeChanged(double lo, double hi, QwtSubplotWidget *source);
    void cursorMoved(double x, QwtSubplotWidget *source);
    void legendToggled(const QString &key, bool visible);
    // 图例项右键：宿主弹菜单做改色/移除；机制库只报 key 与全局坐标。
    void legendContextMenu(const QString &key, const QPoint &globalPos);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    struct Series
    {
        QwtPlotCurve *curve = nullptr;
        QString key;
        SeriesStyle style = SeriesStyle::Lines;
        QColor ink;
        int count = 0;
        bool visible = true;
    };
    void applySeriesStyle(Series &s);
    void updateChrome(); // 依据 m_chart / 显示开关统一决定轴、网格、图例的可见性
    void onLegendChecked(const QVariant &itemInfo, bool on);
    void onPickerMoved(const QPointF &pos);
    void onZoomed(const QRectF &rect);
    void emitXRange();

    QwtPlotGrid *m_grid = nullptr;
    QwtLegend *m_legend = nullptr;
    QwtPlotAxisZoomer *m_zoomer = nullptr;
    QwtPlotPanner *m_panner = nullptr;
    QwtPlotPicker *m_picker = nullptr;
    QwtPlotMagnifier *m_magnifier = nullptr;
    QwtPlotMarker *m_syncCursor = nullptr;
    QwtPlotMarker *m_playhead = nullptr;
    QwtOverlayItem *m_overlay = nullptr;
    QVector<Series> m_series;
    QwtChartItem *m_chart = nullptr;
    bool m_gridVisible = true;
    bool m_boxVisible = true;
    QRectF m_baseline;
    QColor m_ink = QColor(0x4f, 0xc3, 0xff);
    QColor m_gridInk = QColor(0x30, 0x39, 0x46);
    QColor m_cursorInk = QColor(0xff, 0x00, 0x80);
    QString m_tool = QStringLiteral("pan");
    char m_zoomAxisLock = 0; // 'x' / 'y' / 0
    bool m_linkX = true;
    bool m_legendVisible = false; // QWidget::isVisible 在未 show 的窗口树上恒 false，显式维护开关态
    bool m_updating = false;      // 抑制 link X 同步回环
    DropAcceptor m_dropAcceptor;
    DropHandler m_dropHandler;
};

} // namespace nextpilot::plotscope::qwtplot
