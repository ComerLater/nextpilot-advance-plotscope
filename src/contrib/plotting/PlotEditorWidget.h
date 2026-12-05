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

class QFocusEvent;
class QTabWidget;

namespace nextpilot::plotscope::fastplot {
class Figure;
class Axes;
class ArrayData;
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
    // 交互组（视口导航）
    void zoomIn();
    void zoomOut();
    void resetView();
    // 页面组
    void newPage();
    void closeCurrentPage();
    // 布局组
    void addAxes();
    void removeAxes();
    void setGridLayout(int rows, int cols);
    // 图表类型组
    void setChartType(const QString &kind);
    // 导出组
    bool exportPng(const QString &path);
    bool exportCsv(const QString &path);

private slots:
    void applyTheme();

protected:
    void focusInEvent(QFocusEvent *event) override;

private:
    void markDirty(bool dirty);
    bool writeTo(const QString &path);
    void loadFrom(const QString &path);
    void renderDocument(const QJsonObject &doc);
    void renderCanvas(nextpilot::plotscope::fastplot::Axes *axes, const QJsonObject &canvas, int index);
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
    bool m_dirty = false;
    std::function<void(bool)> m_dirtyCallback;
    std::function<void(PlotEditorWidget *)> m_focusCallback;
};

} // namespace nextpilot::plotscope::plot
