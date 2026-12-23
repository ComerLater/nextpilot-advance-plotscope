#pragma once

// Qwt 特殊图表绘制项：把 bar / histogram / fft / traj3d / map / surface3d /
// horizon / compass / gauge 九类画布统一挂在 QwtPlot 的画布上，共用 Qwt 的
// 缩放、平移、截图与主题下发机制。
// 机制库纯净：只收实色与纯数值数据，不认识主题服务、数据集与 MIME。

#include <qwt_plot_item.h>

#include <QColor>
#include <QRectF>
#include <QString>
#include <QStringList>
#include <QVector>

class QPainter;
class QwtScaleMap;

namespace nextpilot::plotscope::qwtplot {

// 一个特殊图表的完整绘制输入。所有数组都是值拷贝，调用方可安全释放入参。
struct QwtChartSpec
{
    QString chartType; // bar / histogram / fft / traj3d / map / surface3d / horizon / compass / gauge
    QString title;
    QStringList labels;            // bar 类别标签、3D/map 的通道名
    QVector<double> x;             // 主序列 X（时间）或轨迹第一通道
    QVector<double> y;             // 主序列 Y 或轨迹第二通道
    QVector<double> z;             // traj3d 第三通道
    QVector<QVector<double>> rows; // surface3d / waterfall 各行
    double scalarA = 0.0;          // horizon roll / compass heading / gauge value
    double scalarB = 0.0;          // horizon pitch / gauge lo
    double scalarC = 1.0;          // gauge hi / fft 采样间隔 dt
    int bins = 12;                 // histogram 箱数
    QColor ink = QColor(0x8a, 0x94, 0xa0);
    QColor accent = QColor(0x4f, 0xc3, 0xff);
    QColor labelInk = QColor(0x8a, 0x94, 0xa0);
};

// 判定某 chartType 是否需要特殊图表项（而非 QwtPlotCurve 曲线）。
// 返回 false 表示 timeseries / xy / scatter 等坐标系曲线类。
bool isSpecialChartType(const QString &chartType);

// 仪表/3D 类不需要笛卡尔坐标轴与网格，由图表项在画布内自绘参照系。
bool isChromeFreeChartType(const QString &chartType);

class QwtChartItem final : public QwtPlotItem
{
public:
    QwtChartItem();
    ~QwtChartItem() override;

    void setSpec(const QwtChartSpec &spec);
    const QwtChartSpec &spec() const { return m_spec; }
    void applyColors(const QColor &ink, const QColor &accent, const QColor &labelInk);

    int rtti() const override { return QwtPlotItem::Rtti_PlotUserItem + 42; }
    void draw(QPainter *painter, const QwtScaleMap &xMap, const QwtScaleMap &yMap, const QRectF &rect) const override;
    QRectF boundingRect() const override;

private:
    void drawBar(QPainter *painter, const QRectF &rect) const;
    void drawHistogram(QPainter *painter, const QRectF &rect) const;
    void drawFft(QPainter *painter, const QRectF &rect) const;
    void drawTrack(QPainter *painter, const QRectF &rect) const;
    void drawTrajectory3D(QPainter *painter, const QRectF &rect) const;
    void drawWaterfall(QPainter *painter, const QRectF &rect) const;
    void drawHorizon(QPainter *painter, const QRectF &rect) const;
    void drawCompass(QPainter *painter, const QRectF &rect) const;
    void drawGauge(QPainter *painter, const QRectF &rect) const;

    QwtChartSpec m_spec;
};

} // namespace nextpilot::plotscope::qwtplot
