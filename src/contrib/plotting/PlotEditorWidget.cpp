#include "PlotEditorWidget.h"

#include "fastplot/Axes.h"
#include "fastplot/Figure.h"
#include "fastplot/Line.h"
#include "fastplot/Panner.h"
#include "fastplot/Picker.h"
#include "fastplot/PlotData.h"
#include "fastplot/Viewport.h"
#include "fastplot/Zoomer.h"
#include "platform/theme/common/themeService.h"

#include <QEvent>
#include <QFile>
#include <QFocusEvent>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QTabBar>
#include <QTabWidget>
#include <QVBoxLayout>
#include <QtMath>

#include <limits>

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
    m_interactions.clear();
    m_abStates.clear();
    m_bookmarks.clear();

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
            attachInteractions(axes);
        }
        for (int ai = 0; ai < figure->axesCount(); ++ai)
            figure->axesAt(ai)->replot();

        const QString title = page.value(QStringLiteral("title")).toString();
        m_plotTabs->addTab(figure, title.isEmpty() ? QStringLiteral("页 %1").arg(pageIndex + 1) : title);
        m_pages.append(figure);
        m_abStates.append(ABState{});
        m_bookmarks.append(QVector<QVariant>());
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

// ---- 交互三件套：直接用库组件，parent=Axes 随页析构，不碰老 Interaction ----
void PlotEditorWidget::attachInteractions(fastplot::Axes *axes)
{
    if (!axes)
        return;
    auto *zoomer = new fastplot::Zoomer(axes, axes); // 滚轮缩放 / 右键框选 / 键盘 + - 0 方向键
    auto *panner = new fastplot::Panner(axes, axes); // 左键拖拽平移
    auto *picker = new fastplot::Picker(axes, axes); // 悬停十字光标
    // 本 widget 也过滤 Axes 事件：Ctrl+左键=A/B、Shift+左键=书签、Esc=清 A/B。
    // 后装先跑，修饰键事件先被这里拦下，普通拖拽仍落到 panner/zoomer。
    axes->installEventFilter(this);
    // 三态工具默认值：pan 模式——左键平移，滚轮缩放；放大/缩小工具切到 Zoomer 左键框选。
    panner->setEnabled(m_tool == QStringLiteral("pan"));
    zoomer->setLeftBand(m_tool == QStringLiteral("zoomIn") || m_tool == QStringLiteral("zoomOut"));
    zoomer->setBandZoomOut(m_tool == QStringLiteral("zoomOut"));
    // 悬停读数：Picker 只发数据坐标，格式化/采样在本视图层做。
    QObject::connect(picker, &fastplot::Picker::hovered, this, [this, axes](double x, double, bool valid) {
        refreshReadout(axes, x);
        if (!valid)
            axes->setCursorReadout(0.0, false, false, QString(), {});
        axes->update();
    });
    m_interactions.append(InteractionSet{zoomer, panner, picker});
}

bool PlotEditorWidget::eventFilter(QObject *watched, QEvent *event)
{
    // Ctrl+左键：A/B；Shift+左键：时间书签；Esc：清 A/B。
    // 只转给当前 Axes，其它事件交回库组件（Zoomer/Panner/Picker）。
    auto *axes = qobject_cast<fastplot::Axes *>(watched);
    if (!axes || axes != currentAxes())
        return QWidget::eventFilter(watched, event);
    if (event->type() == QEvent::MouseButtonPress)
    {
        auto *m = static_cast<QMouseEvent *>(event);
        if (m->button() == Qt::LeftButton && axes->plotRect().contains(m->pos()))
        {
            if (m->modifiers() & Qt::ControlModifier)
            {
                toggleAB();
                return true;
            }
            if (m->modifiers() & Qt::ShiftModifier)
            {
                addBookmark();
                return true;
            }
        }
    }
    else if (event->type() == QEvent::KeyPress)
    {
        auto *k = static_cast<QKeyEvent *>(event);
        if (k->key() == Qt::Key_Escape && abEnabled())
        {
            toggleAB(); // 已开启则清除
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void PlotEditorWidget::refreshReadout(fastplot::Axes *axes, double x)
{
    if (!axes || axes->curveCount() == 0)
        return;
    QVector<fastplot::Axes::ReadoutRow> rows;
    for (int i = 0; i < axes->curveCount() && rows.size() < 8; ++i)
    {
        const fastplot::Line &line = axes->curveAt(i);
        if (!line.isVisible() || !line.data())
            continue;
        const fastplot::IPlotData *data = line.data();
        qsizetype best = 0;
        double bestDx = std::numeric_limits<double>::max();
        for (qsizetype j = 0; j < data->size(); ++j)
        {
            const double dx = std::fabs(data->xAt(j) - x);
            if (dx < bestDx)
            {
                bestDx = dx;
                best = j;
            }
        }
        rows.append({QStringLiteral("曲线 %1").arg(i + 1), QString::number(data->yAt(best), 'g', 6), line.ink()});
    }
    const QString header = QStringLiteral("t = %1 s").arg(x, 0, 'f', 3);
    axes->setCursorReadout(x, true, false, header, rows);
}

void PlotEditorWidget::applyAB(fastplot::Axes *axes, double a, double b, bool hasB)
{
    if (!axes)
        return;
    QVector<fastplot::Axes::ReadoutRow> rows;
    bool triangle = false;
    double ayPix = 0.0, byPix = 0.0;
    const double dt = b - a;
    auto sample = [](const fastplot::IPlotData *data, double t, double *out) {
        if (!data || data->size() == 0)
            return false;
        qsizetype best = 0;
        double bestDx = std::numeric_limits<double>::max();
        for (qsizetype i = 0; i < data->size(); ++i)
        {
            const double dx = std::fabs(data->xAt(i) - t);
            if (dx < bestDx)
            {
                bestDx = dx;
                best = i;
            }
        }
        *out = data->yAt(best);
        return true;
    };
    for (int i = 0; i < axes->curveCount() && rows.size() < 6; ++i)
    {
        const fastplot::Line &line = axes->curveAt(i);
        if (!line.isVisible() || !line.data())
            continue;
        double va = 0.0, vb = 0.0;
        const bool oka = sample(line.data(), a, &va);
        const bool okb = hasB && sample(line.data(), b, &vb);
        const QString dy = (oka && okb) ? QString::number(vb - va, 'g', 6) : QStringLiteral("--");
        const QString k = (oka && okb && std::fabs(dt) > 1e-12)
                              ? QString::number((vb - va) / dt, 'g', 5) + QStringLiteral("/s")
                              : QStringLiteral("--");
        rows.append({QStringLiteral("曲线 %1").arg(i + 1), QStringLiteral("Δy %1  k %2").arg(dy, k), line.ink()});
        if (!triangle && oka && okb && line.yAxis() == fastplot::AxisSide::Left)
        {
            const QRectF plot = axes->plotRect();
            const double lo = axes->viewport().yLower();
            const double hi = axes->viewport().yUpper();
            if (hi > lo)
            {
                ayPix = plot.bottom() - plot.height() * (va - lo) / (hi - lo);
                byPix = plot.bottom() - plot.height() * (vb - lo) / (hi - lo);
                triangle = true;
            }
        }
    }
    const QString header =
        hasB ? QStringLiteral("Δx = %1 s（时间轴）").arg(dt, 0, 'f', 4) : QStringLiteral("A = %1 s").arg(a, 0, 'f', 4);
    axes->setAB(true, a, b, hasB, header, rows, triangle, ayPix, byPix, 0.0);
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

// ---- 三态工具：pan 走 Panner 左键拖动；zoomIn/zoomOut 交给 Zoomer 左键框选 ----
void PlotEditorWidget::setTool(const QString &tool)
{
    m_tool = tool;
    const bool pan = tool == QStringLiteral("pan");
    const bool zoomOut = tool == QStringLiteral("zoomOut");
    const bool band = tool == QStringLiteral("zoomIn") || zoomOut;
    for (const InteractionSet &set : m_interactions)
    {
        if (set.panner)
            set.panner->setEnabled(pan);
        if (set.zoomer)
        {
            set.zoomer->setLeftBand(band);
            set.zoomer->setBandZoomOut(zoomOut);
        }
    }
}

void PlotEditorWidget::toggleAB()
{
    const int cur = currentPlotPage();
    if (cur < 0 || cur >= m_abStates.size())
        return;
    fastplot::Axes *axes = currentAxes();
    if (!axes)
        return;
    ABState &state = m_abStates[cur];
    if (state.enabled)
    {
        axes->setAB(false, 0, 0, false, QString(), {}, false, 0, 0, 0.0);
        state.enabled = false;
        axes->update();
        return;
    }
    // 以视口中点为中心生成一组 A/B，间距约视窗 10%（对齐老 Ctrl+左键行为）。
    const double lo = axes->viewport().xLower();
    const double hi = axes->viewport().xUpper();
    const double center = axes->cursorReadoutActive() ? axes->cursorReadoutX() : lo;
    const double span = qMax(1e-9, hi - lo) * 0.10;
    state.a = center - span * 0.5;
    state.b = center + span * 0.5;
    state.enabled = true;
    applyAB(axes, state.a, state.b, true);
}

bool PlotEditorWidget::abEnabled() const
{
    const int cur = currentPlotPage();
    return cur >= 0 && cur < m_abStates.size() && m_abStates.at(cur).enabled;
}

void PlotEditorWidget::addBookmark()
{
    const int cur = currentPlotPage();
    fastplot::Axes *axes = currentAxes();
    if (cur < 0 || cur >= m_bookmarks.size() || !axes)
        return;
    double t = axes->cursorReadoutActive() ? axes->cursorReadoutX() : axes->viewport().xLower();
    m_bookmarks[cur].append(QVariantMap{{QStringLiteral("t"), t},
                                        {QStringLiteral("label"), QStringLiteral("t=%1").arg(t, 0, 'f', 3)},
                                        {QStringLiteral("selected"), false}});
    QVector<fastplot::Axes::BookmarkMark> marks;
    for (const QVariant &v : m_bookmarks.at(cur))
    {
        const QVariantMap m = v.toMap();
        marks.append({m.value(QStringLiteral("label")).toString(), m.value(QStringLiteral("t")).toDouble(),
                      m.value(QStringLiteral("label")).toString(), m.value(QStringLiteral("selected")).toBool()});
    }
    axes->setBookmarks(marks);
}

int PlotEditorWidget::bookmarkCount() const
{
    const int cur = currentPlotPage();
    return cur >= 0 && cur < m_bookmarks.size() ? m_bookmarks.at(cur).size() : 0;
}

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

int PlotEditorWidget::axesCount() const
{
    fastplot::Figure *figure = currentFigure();
    return figure ? figure->axesCount() : 0;
}

void PlotEditorWidget::splitHorizontal()
{
    // 左右拆分：把当前页补到 2 列，每个坐标系占一列。
    setGridLayout(1, 2);
    markDirty(true);
}

void PlotEditorWidget::splitVertical()
{
    // 上下拆分：把当前页补到 2 行，每个坐标系占一行。
    setGridLayout(2, 1);
    markDirty(true);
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

bool PlotEditorWidget::screenshot(const QString &path)
{
    // 截图 = PNG 另存，走 fastplot 所见即所得离屏渲染。
    return exportPng(path);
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
