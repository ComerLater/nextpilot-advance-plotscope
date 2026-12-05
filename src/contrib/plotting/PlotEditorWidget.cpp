#include "PlotEditorWidget.h"

#include "fastplot/Axes.h"
#include "fastplot/Figure.h"
#include "fastplot/Line.h"
#include "fastplot/PlotData.h"
#include "platform/theme/common/themeService.h"

#include <QFile>
#include <QFocusEvent>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QTabBar>
#include <QTabWidget>
#include <QVBoxLayout>
#include <QtMath>

namespace nextpilot::plotscope::plot {
namespace {

QJsonObject defaultDocument()
{
    QJsonObject canvas;
    canvas.insert(QStringLiteral("id"), QStringLiteral("c1"));
    canvas.insert(QStringLiteral("viewType"), QStringLiteral("timeseries"));
    canvas.insert(QStringLiteral("title"), QStringLiteral("示例曲线"));
    QJsonArray channels;
    channels.append(QStringLiteral("demo.t"));
    channels.append(QStringLiteral("demo.y"));
    canvas.insert(QStringLiteral("channels"), channels);

    QJsonObject root;
    root.insert(QStringLiteral("kind"), QStringLiteral("canvas"));
    root.insert(QStringLiteral("canvas"), canvas);

    QJsonObject page;
    page.insert(QStringLiteral("id"), QStringLiteral("p1"));
    page.insert(QStringLiteral("title"), QStringLiteral("页 1"));
    page.insert(QStringLiteral("root"), root);

    QJsonArray pages;
    pages.append(page);

    QJsonObject doc;
    doc.insert(QStringLiteral("version"), 1);
    doc.insert(QStringLiteral("name"), QStringLiteral("新绘图"));
    doc.insert(QStringLiteral("pages"), pages);
    return doc;
}

} // namespace

PlotEditorWidget::PlotEditorWidget(nextpilot::plotscope::workbench::IThemeService *theme,
                                   const nextpilot::plotscope::workbench::IResourceEditorInput &ref, QWidget *parent)
    : QWidget(parent), m_theme(theme), m_ref(ref)
{
    auto *root = new QVBoxLayout(this);

    // 文档内绘图页签：一页 = 一套 Figure。documentMode 让页签融入编辑器内容，
    // 与工作台顶层的 editor tab 分层；scroll buttons 支撑很多页时横向滚动。
    // .psplot 只作资源被读写，原始 JSON 不摊成文本编辑区；新建/打开/保存/校验/预览
    // 这类文本编辑器动作也不进绘图页——打开走工作台编辑器，保存走 provider 的
    // customEditor 语义，内容区只留绘图页签本身。
    m_plotTabs = new QTabWidget(this);
    m_plotTabs->setDocumentMode(true);
    m_plotTabs->setUsesScrollButtons(true);
    m_plotTabs->tabBar()->setExpanding(false);
    m_plotTabs->tabBar()->setElideMode(Qt::ElideRight);
    root->addWidget(m_plotTabs, 1);

    m_sampleX.resize(64);
    m_sampleY.resize(64);
    for (int i = 0; i < 64; ++i)
    {
        const double x = i / 63.0 * 10.0;
        m_sampleX[i] = x;
        m_sampleY[i] = qSin(x);
    }

    applyTheme();
    if (m_theme)
        m_themeConnection = m_theme->onDidChangeTheme([this](const QString &) { applyTheme(); });

    loadFrom(m_ref.resource);
}

PlotEditorWidget::~PlotEditorWidget() { disconnect(m_themeConnection); }

void PlotEditorWidget::applyTheme()
{
    if (!m_theme)
        return;
    const QColor background = m_theme->color(QStringLiteral("editor.background"));
    const QColor grid = m_theme->color(QStringLiteral("tree.indentGuidesStroke"));

    m_plotTabs->setStyleSheet(QStringLiteral("QTabWidget::pane{border:1px solid %1;}").arg(grid.name()));
    for (fastplot::Figure *page : m_pages)
        if (page && page->axes())
            page->axes()->setBackground(background);
}

void PlotEditorWidget::markDirty(bool dirty)
{
    if (m_dirty == dirty)
        return;
    m_dirty = dirty;
    if (m_dirtyCallback)
        m_dirtyCallback(dirty);
}

void PlotEditorWidget::renderDocument(const QJsonObject &doc)
{
    // 重建文档内页签：ArrayData 是非拥有视图，曲线只存裸指针。
    // 顺序要紧——先拆掉旧 Figure（曲线随之析构），再清 m_curveData，
    // 最后逐页造新 Figure 并把新数据 push_back 进 deque（尾部追加不搬动旧元素）。
    m_plotTabs->clear();
    m_pages.clear();
    m_curveData.clear();

    const QJsonArray pages = doc.value(QStringLiteral("pages")).toArray();
    int pageIndex = 0;
    for (const QJsonValue &value : pages)
    {
        const QJsonObject page = value.toObject();
        const QJsonObject root = page.value(QStringLiteral("root")).toObject();

        auto *figure = new fastplot::Figure(m_plotTabs);
        // 页内布局树：root 是 canvas 就一个 Axes；否则把 child canvas 铺成多个 Axes。
        QVector<QJsonObject> canvases;
        if (root.value(QStringLiteral("kind")).toString() == QStringLiteral("canvas"))
            canvases.append(root.value(QStringLiteral("canvas")).toObject());
        else
            for (const QJsonValue &child : root.value(QStringLiteral("children")).toArray())
            {
                const QJsonObject node = child.toObject();
                if (node.value(QStringLiteral("kind")).toString() == QStringLiteral("canvas"))
                    canvases.append(node.value(QStringLiteral("canvas")).toObject());
            }
        if (canvases.isEmpty())
            canvases.append(QJsonObject()); // 空布局也显示一个空坐标系

        for (int ci = 0; ci < canvases.size(); ++ci)
        {
            fastplot::Axes *axes = (ci == 0) ? figure->axes() : figure->addAxes();
            renderCanvas(axes, canvases.at(ci), pageIndex * 100 + ci);
        }
        for (int ai = 0; ai < figure->axesCount(); ++ai)
            figure->axesAt(ai)->replot();

        const QString title = page.value(QStringLiteral("title")).toString();
        m_plotTabs->addTab(figure, title.isEmpty() ? QStringLiteral("页 %1").arg(pageIndex + 1) : title);
        m_pages.append(figure);
        ++pageIndex;
    }
}

int PlotEditorWidget::plotPageCount() const { return m_pages.size(); }

QString PlotEditorWidget::plotPageTitle(int index) const { return m_plotTabs ? m_plotTabs->tabText(index) : QString(); }

void PlotEditorWidget::setCurrentPlotPage(int index)
{
    if (m_plotTabs)
        m_plotTabs->setCurrentIndex(index);
}

int PlotEditorWidget::currentPlotPage() const { return m_plotTabs ? m_plotTabs->currentIndex() : -1; }

void PlotEditorWidget::focusInEvent(QFocusEvent *event)
{
    QWidget::focusInEvent(event);
    if (m_focusCallback)
        m_focusCallback(this);
}

fastplot::Figure *PlotEditorWidget::currentFigure() const
{
    const int i = currentPlotPage();
    if (i < 0 || i >= m_pages.size())
        return nullptr;
    return m_pages.at(i);
}

fastplot::Axes *PlotEditorWidget::currentAxes() const
{
    fastplot::Figure *figure = currentFigure();
    return figure ? figure->axes() : nullptr;
}

// ---- 显示组 ----
void PlotEditorWidget::setGridVisible(bool visible)
{
    if (fastplot::Axes *axes = currentAxes())
    {
        axes->setGridVisible(visible);
        axes->replot();
    }
}

void PlotEditorWidget::setBoxVisible(bool visible)
{
    if (fastplot::Axes *axes = currentAxes())
    {
        axes->setBoxVisible(visible);
        axes->replot();
    }
}

void PlotEditorWidget::setLegendVisible(bool visible)
{
    if (fastplot::Axes *axes = currentAxes())
    {
        axes->setLegendVisible(visible);
        axes->replot();
    }
}

void PlotEditorWidget::autoScale()
{
    if (fastplot::Axes *axes = currentAxes())
    {
        axes->autoScale();
        axes->replot();
    }
}

// ---- 交互组：视口导航用 setXRange/setYRange 实现 zoom/pan ----
void PlotEditorWidget::zoomIn()
{
    if (fastplot::Axes *axes = currentAxes())
    {
        const double xc = (axes->viewport().xLower() + axes->viewport().xUpper()) / 2.0;
        const double yc = (axes->viewport().yLower() + axes->viewport().yUpper()) / 2.0;
        const double xr = (axes->viewport().xUpper() - axes->viewport().xLower()) * 0.4;
        const double yr = (axes->viewport().yUpper() - axes->viewport().yLower()) * 0.4;
        axes->setXRange(xc - xr, xc + xr);
        axes->setYRange(yc - yr, yc + yr);
        axes->replot();
    }
}

void PlotEditorWidget::zoomOut()
{
    if (fastplot::Axes *axes = currentAxes())
    {
        const double xc = (axes->viewport().xLower() + axes->viewport().xUpper()) / 2.0;
        const double yc = (axes->viewport().yLower() + axes->viewport().yUpper()) / 2.0;
        const double xr = (axes->viewport().xUpper() - axes->viewport().xLower()) * 0.6;
        const double yr = (axes->viewport().yUpper() - axes->viewport().yLower()) * 0.6;
        axes->setXRange(xc - xr, xc + xr);
        axes->setYRange(yc - yr, yc + yr);
        axes->replot();
    }
}

void PlotEditorWidget::resetView() { autoScale(); }

// ---- 页面组：操作文档 pages[] 后重渲染，脏标记置位 ----
void PlotEditorWidget::newPage()
{
    QJsonArray pages = m_document.value(QStringLiteral("pages")).toArray();
    QJsonObject canvas;
    canvas.insert(QStringLiteral("id"), QStringLiteral("c"));
    canvas.insert(QStringLiteral("viewType"), QStringLiteral("timeseries"));
    canvas.insert(QStringLiteral("title"), QStringLiteral("新画布"));
    QJsonObject root;
    root.insert(QStringLiteral("kind"), QStringLiteral("canvas"));
    root.insert(QStringLiteral("canvas"), canvas);
    QJsonObject page;
    page.insert(QStringLiteral("id"), QStringLiteral("p"));
    page.insert(QStringLiteral("title"), QStringLiteral("页 %1").arg(pages.size() + 1));
    page.insert(QStringLiteral("root"), root);
    pages.append(page);
    m_document.insert(QStringLiteral("pages"), pages);
    renderDocument(m_document);
    setCurrentPlotPage(pages.size() - 1);
    markDirty(true);
}

void PlotEditorWidget::closeCurrentPage()
{
    const int cur = currentPlotPage();
    QJsonArray pages = m_document.value(QStringLiteral("pages")).toArray();
    if (cur < 0 || cur >= pages.size() || pages.size() <= 1)
        return; // 至少保留一页
    pages.removeAt(cur);
    m_document.insert(QStringLiteral("pages"), pages);
    renderDocument(m_document);
    setCurrentPlotPage(qMin(cur, pages.size() - 1));
    markDirty(true);
}

// ---- 布局组：当前页 Figure 增删坐标系 / 网格布局 ----
void PlotEditorWidget::addAxes()
{
    if (fastplot::Figure *figure = currentFigure())
    {
        figure->addAxes();
        figure->update();
    }
}

void PlotEditorWidget::removeAxes()
{
    if (fastplot::Figure *figure = currentFigure())
        if (figure->axesCount() > 1)
        {
            // Figure 无删除接口，整页重渲染回落为单坐标系（保持纯逻辑，不改库）。
            renderDocument(m_document);
        }
}

void PlotEditorWidget::setGridLayout(int rows, int cols)
{
    if (fastplot::Figure *figure = currentFigure())
    {
        const int need = rows * cols;
        while (figure->axesCount() < need)
            figure->addAxes();
        for (int i = 0; i < figure->axesCount(); ++i)
            figure->subplot(rows, cols, i);
        figure->update();
    }
}

// ---- 图表类型组：改当前页 canvas 的 viewType 并重渲染 ----
void PlotEditorWidget::setChartType(const QString &kind)
{
    const int cur = currentPlotPage();
    QJsonArray pages = m_document.value(QStringLiteral("pages")).toArray();
    if (cur < 0 || cur >= pages.size() || kind.isEmpty())
        return;
    QJsonObject page = pages.at(cur).toObject();
    QJsonObject root = page.value(QStringLiteral("root")).toObject();
    QJsonObject canvas = root.value(QStringLiteral("canvas")).toObject();
    canvas.insert(QStringLiteral("viewType"), kind);
    root.insert(QStringLiteral("canvas"), canvas);
    page.insert(QStringLiteral("root"), root);
    pages.replace(cur, page);
    m_document.insert(QStringLiteral("pages"), pages);
    renderDocument(m_document);
    setCurrentPlotPage(cur);
    markDirty(true);
}

// ---- 导出组：fastplot 原生导出 ----
bool PlotEditorWidget::exportPng(const QString &path)
{
    fastplot::Axes *axes = currentAxes();
    return axes && axes->exportPng(path);
}

bool PlotEditorWidget::exportCsv(const QString &path)
{
    fastplot::Axes *axes = currentAxes();
    return axes && axes->exportCsv(path);
}

void PlotEditorWidget::renderCanvas(fastplot::Axes *axes, const QJsonObject &canvas, int index)
{
    if (!axes)
        return;
    const QString title = canvas.value(QStringLiteral("title")).toString();
    axes->setTitle(title.isEmpty() ? QStringLiteral("画布 %1").arg(index + 1) : title);
    axes->setGridVisible(true);
    axes->setBoxVisible(true);

    axes->clearCurves();
    const QColor ink = m_theme ? m_theme->color(QStringLiteral("charts.foreground")) : QColor(0x4f, 0xc3, 0xff);
    m_curveData.push_back(fastplot::ArrayData(m_sampleX.constData(), m_sampleY.constData(), m_sampleX.size(),
                                              static_cast<quint64>(index) + 1));
    // 取回引用而非下标：deque 尾部追加不搬动已有元素，引用在整个文档生命周期稳定。
    axes->plot(fastplot::Line::fromData(&m_curveData.back(), ink, 1.6));
    axes->autoScale();
}

bool PlotEditorWidget::dirty() const { return m_dirty; }

bool PlotEditorWidget::save() { return writeTo(m_ref.resource); }

bool PlotEditorWidget::saveAs(const nextpilot::plotscope::workbench::IResourceEditorInput &ref)
{
    if (!writeTo(ref.resource))
        return false;
    m_ref = ref;
    markDirty(false);
    return true;
}

bool PlotEditorWidget::writeTo(const QString &path)
{
    if (path.isEmpty())
        return false;
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    file.write(QJsonDocument(m_document).toJson(QJsonDocument::Indented));
    markDirty(false);
    return true;
}

void PlotEditorWidget::loadFrom(const QString &path)
{
    QFile file(path);
    QByteArray content;
    if (file.open(QIODevice::ReadOnly))
        content = file.readAll();
    if (content.isEmpty())
        m_document = defaultDocument();
    else
    {
        QJsonParseError parseError;
        const QJsonDocument parsed = QJsonDocument::fromJson(content, &parseError);
        if (parseError.error == QJsonParseError::NoError && parsed.isObject())
            m_document = parsed.object();
        else
            m_document = defaultDocument(); // 损坏文件回落到默认文档，不让绘图页崩掉
    }
    renderDocument(m_document);
    markDirty(false);
}

} // namespace nextpilot::plotscope::plot
