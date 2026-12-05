#pragma once

#include "workbench/common/editor/editorInput.h"
#include "fastplot/PlotData.h"

#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QVector>
#include <QWidget>

#include <QMetaObject>

#include <deque>
#include <functional>

class QEvent;
class QFocusEvent;
class QTabWidget;

namespace nextpilot::plotscope::fastplot {
class Figure;
class Axes;
class ArrayData;
class Zoomer;
class Panner;
class Picker;
} // namespace nextpilot::plotscope::fastplot

namespace nextpilot::plotscope::workbench {
class IThemeService;
}

namespace nextpilot::plotscope::plot {

// 绘图页控件：内容区是 fastplot 绘图页签（一页一套 Figure），文档数据内存持有。
// .psplot 只作为 customEditor 资源被读取/写回，不把原始 JSON 摊成文本编辑区。
// 纯视图 + 直接解析文档 JSON 调 fastplot，不经过意图注册、数据集门面或命令表。
class PlotEditorWidget final : public QWidget
{
    Q_OBJECT
public:
    PlotEditorWidget(nextpilot::plotscope::workbench::IThemeService *theme,
                     const nextpilot::plotscope::workbench::IResourceEditorInput &ref, QWidget *parent = nullptr);
    ~PlotEditorWidget() override;

    bool save();
    bool saveAs(const nextpilot::plotscope::workbench::IResourceEditorInput &ref);
    bool dirty() const;
    void setDirtyCallback(std::function<void(bool)> callback) { m_dirtyCallback = std::move(callback); }
    const nextpilot::plotscope::workbench::IResourceEditorInput &resource() const { return m_ref; }

    // 文档内绘图页签：一页 = 一套 Figure，页签数即 pages 数（供 Ribbon 命令操作）。
    int plotPageCount() const;
    QString plotPageTitle(int index) const;
    void setCurrentPlotPage(int index);
    int currentPlotPage() const;

    // 焦点回调：widget 获得焦点时通知 provider 记为本会话的激活绘图页，
    // Ribbon 命令据此定位作用对象（不经过工作台的 Intent/命令总线）。
    void setFocusCallback(std::function<void(PlotEditorWidget *)> callback) { m_focusCallback = std::move(callback); }

    // ---- Ribbon「绘图」页交互命令（作用于当前页 Figure/Axes）----
    // 显示组
    void setGridVisible(bool visible);
    void setBoxVisible(bool visible);
    void setLegendVisible(bool visible);
    void autoScale();
    // 交互组（视口导航）——按钮式 + 库组件鼠标式（Zoomer/Panner/Picker）双入口
    void zoomIn();
    void zoomOut();
    void resetView();
    void setTool(const QString &tool); // pan / zoomIn / zoomOut 三态工具（老 plot.tool 对齐）
    QString tool() const { return m_tool; }
    // A/B 双游标测量（Ctrl+左键 / Ribbon 按钮），作用于当前 Axes
    void toggleAB();
    bool abEnabled() const;
    // 时间书签（Shift+左键 / Ribbon 按钮），作用于当前 Axes
    void addBookmark();
    int bookmarkCount() const;
    // 页面组
    void newPage();
    void closeCurrentPage();
    // 布局组
    void addAxes();
    void removeAxes();
    void setGridLayout(int rows, int cols);
    void splitHorizontal();
    void splitVertical();
    int axesCount() const;
    // 图表类型组
    void setChartType(const QString &kind);
    // 导出组
    bool exportPng(const QString &path);
    bool exportCsv(const QString &path);
    bool screenshot(const QString &path);

private slots:
    void applyTheme();

protected:
    void focusInEvent(QFocusEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void markDirty(bool dirty);
    bool writeTo(const QString &path);
    void loadFrom(const QString &path);
    void renderDocument(const QJsonObject &doc);
    void renderCanvas(nextpilot::plotscope::fastplot::Axes *axes, const QJsonObject &canvas, int index);
    // 给一个 Axes 挂上库自带的交互三件套（滚轮/框选缩放、拖拽平移、十字光标读数）。
    // 事件过滤器随 Axes 析构自动释放；不引入老架构的 Interaction/AxesView。
    void attachInteractions(nextpilot::plotscope::fastplot::Axes *axes);
    // 悬停读数：从曲线最近样本构造逐曲线读数行，喂给 Axes 的 CursorReadoutOverlay。
    void refreshReadout(nextpilot::plotscope::fastplot::Axes *axes, double x);
    // A/B 测量：按首条可见曲线在 [a,b] 上采样，填 Δy/斜率读数 + 直角三角形。
    void applyAB(nextpilot::plotscope::fastplot::Axes *axes, double a, double b, bool hasB);
    // 当前页 Figure / 主 Axes（页签为空时返回 nullptr，命令优雅降级）。
    nextpilot::plotscope::fastplot::Figure *currentFigure() const;
    nextpilot::plotscope::fastplot::Axes *currentAxes() const;

    nextpilot::plotscope::workbench::IThemeService *m_theme = nullptr;
    QMetaObject::Connection m_themeConnection;
    nextpilot::plotscope::workbench::IResourceEditorInput m_ref;
    QJsonObject m_document; // 内存持有的绘图文档，来源/写回 .psplot，但不作为文本显示
    QTabWidget *m_plotTabs = nullptr;
    // 一页一个 Figure，与 JSON 的 pages[] 一一对应；页签切换即换 Figure。
    QVector<nextpilot::plotscope::fastplot::Figure *> m_pages;
    QVector<double> m_sampleX;
    QVector<double> m_sampleY;
    // ArrayData 是非拥有视图：曲线只持裸指针，数据必须活得和 Figure 一样久。
    // 用 deque：尾部 push_back 不会使已有元素的引用失效，页数不受预留容量限制。
    std::deque<nextpilot::plotscope::fastplot::ArrayData> m_curveData;
    // 交互三件套按 Axes 持有（QObject 父子由 Axes 托管，析构随 Figure 一起走）。
    // 用裸指针仅作状态记录，不负责释放。
    struct InteractionSet
    {
        nextpilot::plotscope::fastplot::Zoomer *zoomer = nullptr;
        nextpilot::plotscope::fastplot::Panner *panner = nullptr;
        nextpilot::plotscope::fastplot::Picker *picker = nullptr;
    };
    QVector<InteractionSet> m_interactions;
    QString m_tool = QStringLiteral("pan");
    struct ABState
    {
        bool enabled = false;
        double a = 0.0;
        double b = 0.0;
    };
    QVector<ABState> m_abStates;            // 与 m_pages 一一对应（每页一套 A/B）
    QVector<QVector<QVariant>> m_bookmarks; // 每页一组时间书签（VariantMap: t/label/selected）
    bool m_dirty = false;
    std::function<void(bool)> m_dirtyCallback;
    std::function<void(PlotEditorWidget *)> m_focusCallback;
};

} // namespace nextpilot::plotscope::plot
