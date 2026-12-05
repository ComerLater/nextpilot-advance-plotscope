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

class QAction;
class QTabWidget;
class QTextEdit;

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
// 纯视图 + 直接调 PlotDocument 与 fastplot，不经过意图注册、数据集门面或命令表。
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

    // 文档内绘图页签：一页 = 一套 Figure，页签数即 pages 数（只读观察，供测试/状态栏查询）。
    int plotPageCount() const;
    QString plotPageTitle(int index) const;
    void setCurrentPlotPage(int index);

private slots:
    void onNew();
    void onOpen();
    void onSave();
    void onValidate();
    void onPreview();

private slots:
    void applyTheme();

private:
    QJsonObject currentDocument() const;
    void setStatus(const QString &text);
    void markDirty(bool dirty);
    bool writeTo(const QString &path);
    void loadFrom(const QString &path);
    void renderDocument(const QJsonObject &doc);
    void renderCanvas(nextpilot::plotscope::fastplot::Axes *axes, const QJsonObject &canvas, int index);

    nextpilot::plotscope::workbench::IThemeService *m_theme = nullptr;
    QMetaObject::Connection m_themeConnection;
    nextpilot::plotscope::workbench::IResourceEditorInput m_ref;
    QJsonObject m_document; // 内存持有的绘图文档，来源/写回 .psplot，但不作为文本显示
    QTextEdit *m_validation = nullptr;
    QAction *m_saveButton = nullptr;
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
};

} // namespace nextpilot::plotscope::plot
