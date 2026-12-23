#include "PlotEditorWidget.h"

#include "PlaybackEngine.h"
#include "TimelineWidget.h"
#include "ViewState.h"
#include "GridPickPopup.h"
#include "ChannelMime.h"
#include "QwtSubplotPage.h"
#include "QwtSubplotWidget.h"
#include "platform/theme/common/themeService.h"

#include <QContextMenuEvent>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QEvent>
#include <QFile>
#include <QFocusEvent>
#include <QCursor>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QKeyEvent>
#include <QLabel>
#include <QMimeData>
#include <QMouseEvent>
#include <QPalette>
#include <QTabBar>
#include <QTabWidget>
#include <QVBoxLayout>
#include <QtMath>

#include <limits>

namespace nextpilot::plotscope::plot {
namespace {

// 从页 root 取出 canvases 与缺省 id（renderQwtPage / 文档回写共用口径）。
QVector<QJsonObject> qwtCanvasesOf(const QJsonObject &root)
{
    QVector<QJsonObject> out;
    if (root.value(QStringLiteral("kind")).toString() == QStringLiteral("canvas"))
        out.append(root.value(QStringLiteral("canvas")).toObject());
    else
        for (const QJsonValue &child : root.value(QStringLiteral("children")).toArray())
            if (child.toObject().value(QStringLiteral("kind")).toString() == QStringLiteral("canvas"))
                out.append(child.toObject().value(QStringLiteral("canvas")).toObject());
    return out;
}

QString qwtCanvasId(const QJsonObject &canvas, int index)
{
    const QString id = canvas.value(QStringLiteral("id")).toString();
    return id.isEmpty() ? QStringLiteral("c%1").arg(index + 1) : id;
}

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

QColor themedColor(nextpilot::plotscope::workbench::IThemeService *theme, const char *token, const QColor &fallback)
{
    if (!theme)
        return fallback;
    const QColor c = theme->color(QString::fromLatin1(token));
    return (c.isValid() && c != QColor(QStringLiteral("#FF00FF"))) ? c : fallback;
}

} // namespace

PlotEditorWidget::PlotEditorWidget(nextpilot::plotscope::workbench::IThemeService *theme,
                                   const nextpilot::plotscope::workbench::IResourceEditorInput &ref, QWidget *parent)
    : QWidget(parent), m_theme(theme), m_ref(ref)
{
    // 自定义编辑器也是"编辑器内焦点"：绘图页要能吃掉键盘焦点，否则编辑器的 when 上下文
    // （editorTextFocus）永远为假，Ctrl+S 之类的编辑器命令在绘图页上按不动
    // （对位基准：webview/custom editor 同样进 editorTextFocus）。
    setFocusPolicy(Qt::StrongFocus);
    // 接收 DataExplorer 拖出的 channel_mime / 画布间 series_mime（PJ4 左键拖信号入图）。
    setAcceptDrops(true);
    auto *root = new QVBoxLayout(this);

    // 加载错误横幅：懒创建，默认隐藏；reject 路径填入诊断文本（见 setLoadError）。
    // 放在最顶部，不参与页签/播放条的布局，错误态与已渲染数据并存。
    m_loadErrorLabel = new QLabel(this);
    m_loadErrorLabel->setObjectName(QStringLiteral("plotLoadErrorBanner"));
    m_loadErrorLabel->setWordWrap(true);
    m_loadErrorLabel->setVisible(false);
    root->addWidget(m_loadErrorLabel, 0);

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

    // 播放控制：会话级时间游标 + 底部时间条。有数据时亮出（老 GUI 能力迁入）。
    m_playback = new PlaybackEngine(this);
    m_timeline = new TimelineWidget(m_playback, this);
    m_timeline->setVisible(false);
    root->addWidget(m_timeline, 0);
    // 游标一动就把播放头写到各页；范围由 syncPlaybackRange() 按样本接线（见下）。
    connect(m_playback, &PlaybackEngine::currentTimeChanged, this, [this](double) { applyPlayheadToPages(); });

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

PlotEditorWidget::~PlotEditorWidget()
{
    // 析构期 QObject 子树会逐个删除页容器；屏蔽事件过滤器对当前页的访问，
    // 避免指向正在析构对象的裸指针被 eventFilter 解引用。
    m_rebuilding = true;
    disconnect(m_themeConnection);
}

void PlotEditorWidget::applyTheme()
{
    if (!m_theme)
        return;
    const QColor grid = m_theme->color(QStringLiteral("tree.indentGuidesStroke"));

    m_plotTabs->setStyleSheet(QStringLiteral("QTabWidget::pane{border:1px solid %1;}").arg(grid.name()));
    // 错误横幅用前景色描边；主题色 token 缺失时回退到 palette 的 WindowText。
    const QColor errorInk = m_theme->color(QStringLiteral("errorForeground"));
    const QColor ink = errorInk.isValid() && errorInk != QColor(QStringLiteral("#FF00FF"))
                           ? errorInk
                           : palette().color(QPalette::WindowText);
    m_loadErrorLabel->setStyleSheet(QStringLiteral("color:%1; padding:2px 4px;").arg(ink.name()));
    for (auto *page : m_qwtPages)
        applyThemeToQwtPage(page);
}

// 机制库只收实色，不反查主题服务：这里把 charts.* 解析成实色下发到页。
void PlotEditorWidget::applyThemeToQwtPage(qwtplot::QwtSubplotPage *page)
{
    if (!page)
        return;
    const QColor bg = themedColor(m_theme, "editor.background", QColor(0x10, 0x16, 0x1c));
    const QColor ink = themedColor(m_theme, "charts.foreground", QColor(0x4f, 0xc3, 0xff));
    const QColor grid = themedColor(m_theme, "charts.lines", QColor(0x30, 0x39, 0x46));
    const QColor cursor = themedColor(m_theme, "charts.cursor", QColor(0xff, 0x00, 0x80));
    page->applyColors(bg, ink, grid, cursor);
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
    // 拆除旧页期间屏蔽事件过滤器对 currentAxes() 的访问（见 m_rebuilding 注释）。
    struct RebuildGuard
    {
        bool &flag;
        explicit RebuildGuard(bool &f) : flag(f) { flag = true; }
        ~RebuildGuard() { flag = false; }
    } guard(m_rebuilding);

    // 重建文档内页签：fastplot 退役后每页都是 Qwt/ADS 容器。
    // QTabWidget::clear() 只移除页签、不删除 widget——必须显式 delete 每一页，
    // 否则每次重渲染都会泄漏旧页容器（及其 subplot 与数据拷贝）。
    while (m_plotTabs->count() > 0)
    {
        QWidget *old = m_plotTabs->widget(0);
        m_plotTabs->removeTab(0);
        delete old;
    }
    m_pageWidgets.clear();
    m_qwtPages.clear();
    m_realData.clear();
    m_abStates.clear();
    m_bookmarks.clear();
    qDeleteAll(m_viewStates);
    m_viewStates.clear();

    const QJsonArray pages = doc.value(QStringLiteral("pages")).toArray();
    int pageIndex = 0;
    for (const QJsonValue &value : pages)
    {
        const QJsonObject page = value.toObject();
        const QJsonObject root = page.value(QStringLiteral("root")).toObject();
        const QString title = page.value(QStringLiteral("title")).toString();
        const QString tabTitle = title.isEmpty() ? QStringLiteral("页 %1").arg(pageIndex + 1) : title;

        {
            auto *qwtPage = new qwtplot::QwtSubplotPage(m_plotTabs);
            qwtPage->installEventFilter(this);
            qwtPage->setPlaceholderText(QStringLiteral("左键拖入通道新建子图，拖到已有子图叠加；右键拖两列建 XY 图"));
            qwtPage->setTool(m_tool);
            qwtPage->setZoomAxisLock(m_zoomAxisLock);
            qwtPage->setLinkX(m_linkX);
            qwtPage->setCursorSync(m_cursorSync);
            qwtPage->setDisplayFlags(m_displayGrid, m_displayBox, m_displayLegend);
            applyThemeToQwtPage(qwtPage);
            installQwtDropHandlers(qwtPage);
            connect(qwtPage, &qwtplot::QwtSubplotPage::legendContextMenu, this,
                    [this, pageIndex](const QString &subplotId, const QString &key, const QPoint &globalPos) {
                        onLegendContextMenu(pageIndex, subplotId, key, globalPos);
                    });
            qwtPage->setSubplotCreator([this, pageIndex](const QString &) -> QString {
                const QJsonArray pages = m_document.value(QStringLiteral("pages")).toArray();
                if (pageIndex < 0 || pageIndex >= pages.size())
                    return QString();
                const QJsonObject pageRoot = pages.at(pageIndex).toObject().value(QStringLiteral("root")).toObject();
                const QVector<QJsonObject> canvases = qwtCanvasesOf(pageRoot);
                QStringList used;
                for (int ci = 0; ci < canvases.size(); ++ci)
                    used.append(qwtCanvasId(canvases.at(ci), ci));
                for (int n = 1;; ++n)
                {
                    const QString candidate = QStringLiteral("c%1").arg(n);
                    if (!used.contains(candidate))
                        return candidate;
                }
            });
            connect(qwtPage, &qwtplot::QwtSubplotPage::subplotTitleChanged, this,
                    [this, pageIndex](const QString &subplotId, const QString &title) {
                        onQwtSubplotTitleChanged(pageIndex, subplotId, title);
                    });
            connect(qwtPage, &qwtplot::QwtSubplotPage::subplotCloseRequested, this,
                    [this, pageIndex](const QString &subplotId) { onQwtSubplotCloseRequested(pageIndex, subplotId); });
            connect(qwtPage, &qwtplot::QwtSubplotPage::subplotSplit, this,
                    [this, pageIndex](const QString &sourceId, const QString &newId) {
                        onQwtSubplotSplit(pageIndex, sourceId, newId);
                    });
            renderQwtPage(qwtPage, page, root, pageIndex);
            qwtPage->setPlayhead(m_playback ? m_playback->currentTime() : 0.0, hasPlaybackRange());
            m_plotTabs->addTab(qwtPage, tabTitle);
            m_pageWidgets.append(qwtPage);
            m_qwtPages.append(qwtPage);
            m_abStates.append(ABState{});
            m_bookmarks.append(QVector<QVariant>());
            auto *viewState = new ViewState(this);
            const QVector<qwtplot::QwtSubplotWidget *> subs = qwtPage->subplots();
            if (!subs.isEmpty())
            {
                const QRectF r = subs.first()->viewRect();
                viewState->resetBaseline({r.left(), r.right(), r.top(), r.bottom()});
            }
            m_viewStates.append(viewState);
            ++pageIndex;
            continue;
        }
    }
    // 页重建后游标范围随数据走：新样本决定时间条与播放头的可见性。
    syncPlaybackRange();
}

qwtplot::QwtSubplotPage *PlotEditorWidget::currentQwtPage() const
{
    const int i = currentPlotPage();
    return (i >= 0 && i < m_qwtPages.size()) ? m_qwtPages.at(i) : nullptr;
}

void PlotEditorWidget::setLinkX(bool enabled)
{
    m_linkX = enabled;
    for (auto *page : m_qwtPages)
        if (page)
            page->setLinkX(enabled);
}

void PlotEditorWidget::setCursorSync(bool enabled)
{
    m_cursorSync = enabled;
    for (auto *page : m_qwtPages)
        if (page)
            page->setCursorSync(enabled);
}

void PlotEditorWidget::setZoomAxisLock(char axis)
{
    m_zoomAxisLock = axis;
    for (auto *page : m_qwtPages)
        if (page)
            page->setZoomAxisLock(axis);
}

void PlotEditorWidget::renderQwtPage(qwtplot::QwtSubplotPage *page, const QJsonObject &pageJson,
                                     const QJsonObject &root, int pageIndex)
{
    if (!page)
        return;
    QVector<QJsonObject> canvases;
    if (root.value(QStringLiteral("kind")).toString() == QStringLiteral("canvas"))
        canvases.append(root.value(QStringLiteral("canvas")).toObject());
    else
        for (const QJsonValue &child : root.value(QStringLiteral("children")).toArray())
            if (child.toObject().value(QStringLiteral("kind")).toString() == QStringLiteral("canvas"))
                canvases.append(child.toObject().value(QStringLiteral("canvas")).toObject());
    // 空页不建 subplot：由 QwtSubplotPage 显示投放引导占位（PJ4 空页体验）。

    const QColor ink = themedColor(m_theme, "charts.foreground", QColor(0x4f, 0xc3, 0xff));
    for (int ci = 0; ci < canvases.size(); ++ci)
    {
        const QJsonObject &canvas = canvases.at(ci);
        const QString id = canvas.value(QStringLiteral("id")).toString().isEmpty()
                               ? QStringLiteral("c%1").arg(ci + 1)
                               : canvas.value(QStringLiteral("id")).toString();
        const QString title = canvas.value(QStringLiteral("title")).toString();
        page->addSubplot(id, title.isEmpty() ? QStringLiteral("画布 %1").arg(ci + 1) : title);
        auto *sub = page->subplotById(id);
        if (!sub)
            continue;
        // 画布级 ink 覆盖（图例项右键改色持久化在 canvas.ink），否则用主题前景色。
        const QString inkOverride = canvas.value(QStringLiteral("ink")).toString();
        const QColor curveInk = inkOverride.isEmpty() ? ink : QColor(inkOverride);
        const QString viewType = canvas.value(QStringLiteral("viewType")).toString();
        const qwtplot::SeriesStyle style =
            (viewType == QLatin1String("scatter")) ? qwtplot::SeriesStyle::Scatter : qwtplot::SeriesStyle::Lines;
        const QVector<SampleRef> samples = resolveSamples(canvas);
        // 12 种 chart type 全部由 Qwt 承载：9 种特殊图表挂 QwtChartItem（自绘参照系与标签），
        // 3 种坐标系类（timeseries/xy/scatter）走 QwtPlotCurve + 轴/网格/图例。
        if (qwtplot::isSpecialChartKind(viewType))
        {
            qwtplot::QwtChartSpec spec;
            spec.title = title;
            spec.accent = curveInk;
            spec.labelInk = ink;
            const SampleRef s0 = samples.isEmpty() ? SampleRef{} : samples.first();
            QVector<double> xv;
            QVector<double> yv;
            if (s0.x && s0.y && s0.n > 0)
            {
                xv = QVector<double>(s0.x, s0.x + s0.n);
                yv = QVector<double>(s0.y, s0.y + s0.n);
            }
            spec.x = xv;
            spec.y = yv;
            const double lastX = xv.isEmpty() ? (m_sampleX.isEmpty() ? 0.0 : m_sampleX.last()) : xv.last();
            const double lastY = yv.isEmpty() ? (m_sampleY.isEmpty() ? 0.0 : m_sampleY.last()) : yv.last();
            const double dt = xv.size() > 1 ? (xv.at(1) - xv.at(0)) : 1.0;
            if (viewType == QLatin1String("bar"))
            {
                spec.y.clear();
                for (int i = 0; i < 6; ++i)
                {
                    spec.labels << QStringLiteral("C%1").arg(i + 1);
                    spec.y << (yv.isEmpty() ? 0.0 : yv.at((i * 10) % yv.size()));
                }
            }
            else if (viewType == QLatin1String("histogram"))
                spec.bins = 12;
            else if (viewType == QLatin1String("fft"))
                spec.scalarC = dt;
            else if (viewType == QLatin1String("traj3d"))
            {
                spec.z.resize(xv.size());
                for (int i = 0; i < xv.size(); ++i)
                    spec.z[i] = qCos(xv.at(i));
                for (const SampleRef &s : samples)
                    spec.labels << s.name;
            }
            else if (viewType == QLatin1String("map") || viewType == QLatin1String("track"))
            {
                if (samples.size() >= 2 && samples.at(1).y && samples.at(1).n > 0 && samples.at(0).y)
                {
                    const SampleRef &lon = samples.at(0);
                    const SampleRef &lat = samples.at(1);
                    const qsizetype n = qMin(lon.n, lat.n);
                    spec.x = QVector<double>(lon.y, lon.y + n);
                    spec.y = QVector<double>(lat.y, lat.y + n);
                }
                else
                {
                    for (int i = 0; i < spec.y.size(); ++i)
                        spec.y[i] = qCos(spec.x.at(i));
                }
            }
            else if (viewType == QLatin1String("surface3d") || viewType == QLatin1String("waterfall"))
            {
                spec.rows.reserve(4);
                for (int k = 0; k < 4; ++k)
                {
                    QVector<double> row(spec.x.size());
                    for (int i = 0; i < spec.x.size(); ++i)
                        row[i] = qSin(spec.x.at(i) + k * 0.5);
                    spec.rows.append(row);
                }
            }
            else if (viewType == QLatin1String("horizon") || viewType == QLatin1String("attitude"))
            {
                spec.scalarA = lastY;
                spec.scalarB = lastX * 5.0;
            }
            else if (viewType == QLatin1String("compass"))
                spec.scalarA = lastX * 36.0;
            else if (viewType == QLatin1String("gauge"))
            {
                spec.title = title.isEmpty() ? QStringLiteral("数值") : title;
                spec.scalarA = lastY;
                spec.scalarB = -1.0;
                spec.scalarC = 1.0;
            }
            sub->setChart(viewType, spec);
            sub->recordViewBaseline();
            continue;
        }
        if (viewType == QLatin1String("xy") && samples.size() >= 2)
        {
            // XY 图：第一列的采样值作 X，第二列的采样值作 Y（与 PlotJuggler 4 右键拖两列一致）。
            const SampleRef &xs = samples.at(0);
            const SampleRef &ys = samples.at(1);
            if (xs.y && ys.y && xs.n > 0 && ys.n > 0)
            {
                const qsizetype n = qMin(xs.n, ys.n);
                const QVector<double> xv(xs.y, xs.y + n);
                const QVector<double> yv(ys.y, ys.y + n);
                sub->setSeries(QStringLiteral("%1 / %2").arg(xs.name, ys.name), xv, yv, style, curveInk);
            }
        }
        else
        {
            for (int si = 0; si < samples.size(); ++si)
            {
                const SampleRef &s = samples.at(si);
                if (!s.x || !s.y || s.n <= 0)
                    continue;
                const QVector<double> x(s.x, s.x + s.n);
                const QVector<double> y(s.y, s.y + s.n);
                const QString key = s.name.isEmpty() ? QStringLiteral("曲线 %1").arg(si + 1) : s.name;
                sub->setSeries(key, x, y, style, curveInk);
            }
        }
        // 每 subplot 的视口存档优先于自适应；缺省记基线供 resetView 使用。
        const QByteArray saved = QByteArray::fromBase64(canvas.value(QStringLiteral("viewState")).toString().toUtf8());
        if (saved.isEmpty() || !sub->restoreViewState(saved))
            sub->autoScale();
        sub->recordViewBaseline();
    }
    // 兼容旧 extraAxes 网格声明：补空 subplot。
    const int extra =
        qMax(0, pageJson.value(QStringLiteral("layout")).toObject().value(QStringLiteral("extraAxes")).toInt(0));
    for (int ai = 0; ai < extra; ++ai)
        page->addSubplot(QStringLiteral("extra_%1").arg(ai + 1),
                         QStringLiteral("绘图区 %1").arg(canvases.size() + ai + 1));
    // ADS 布局（位置/尺寸/浮动）存于 page.layout.dockState。
    const QByteArray dock = QByteArray::fromBase64(
        pageJson.value(QStringLiteral("layout")).toObject().value(QStringLiteral("dockState")).toString().toUtf8());
    if (!dock.isEmpty())
        page->restoreDockState(dock);
    // 键盘 X/Y 键态按画布焦点分发，装到页、画布与画布内 focus widget 上。
    for (auto *sub : page->subplots())
    {
        sub->installEventFilter(this);
        if (QWidget *canvas = sub->canvas())
            canvas->installEventFilter(this);
    }
    Q_UNUSED(pageIndex)
}

void PlotEditorWidget::handleQwtDrop(const QMimeData *mime, qwtplot::QwtSubplotPage *page,
                                     const QString &targetSubplotId)
{
    if (!page)
        return;
    // 右键拖两列：无论落点在哪都新建 XY subplot（第一列作 X，第二列作 Y）。
    if (const auto cols = dataengine::channel_mime::decodeColumns(mime); cols.valid)
    {
        acceptXYDropToQwt(page, cols.datasetId, cols.table1, cols.column1, cols.table2, cols.column2);
        return;
    }
    int datasetId = -1;
    QString table, column, key;
    int srcCanvas = -1;
    if (const auto ch = dataengine::channel_mime::decode(mime); ch.valid)
    {
        datasetId = ch.datasetId;
        table = ch.table;
        column = ch.column;
    }
    else if (const auto s = dataengine::series_mime::decode(mime); s.valid)
    {
        datasetId = s.datasetId;
        table = s.table;
        column = s.column;
        srcCanvas = s.srcCanvasId;
        key = s.key;
    }
    if (datasetId < 0 || table.isEmpty() || column.isEmpty())
        return;
    const QString qualified = table + QLatin1Char('.') + column;
    // series_mime 是真“移动”：先从同页源画布移除该通道，再落到目标。
    if (srcCanvas >= 0)
    {
        const int cur = currentPlotPage();
        QJsonArray pages = m_document.value(QStringLiteral("pages")).toArray();
        if (cur >= 0 && cur < pages.size())
        {
            QJsonObject pageJson = pages.at(cur).toObject();
            QJsonObject root = pageJson.value(QStringLiteral("root")).toObject();
            QVector<QJsonObject> canvases;
            if (root.value(QStringLiteral("kind")).toString() == QStringLiteral("canvas"))
                canvases.append(root.value(QStringLiteral("canvas")).toObject());
            else
                for (const QJsonValue &child : root.value(QStringLiteral("children")).toArray())
                    if (child.toObject().value(QStringLiteral("kind")).toString() == QStringLiteral("canvas"))
                        canvases.append(child.toObject().value(QStringLiteral("canvas")).toObject());
            if (srcCanvas < canvases.size())
            {
                QJsonObject src = canvases.at(srcCanvas);
                QJsonArray channels = src.value(QStringLiteral("channels")).toArray();
                const bool matches = key.isEmpty() || key == qualified ||
                                     src.value(QStringLiteral("title")).toString() == key ||
                                     src.value(QStringLiteral("id")).toString() == key || channels.contains(key);
                if (channels.contains(qualified) && matches)
                {
                    for (int i = 0; i < channels.size(); ++i)
                        if (channels.at(i).toString() == qualified)
                        {
                            channels.removeAt(i);
                            break;
                        }
                    src.insert(QStringLiteral("channels"), channels);
                    canvases[srcCanvas] = src;
                    const QString renderer = root.value(QStringLiteral("renderer")).toString();
                    if (canvases.size() == 1)
                    {
                        root.insert(QStringLiteral("kind"), QStringLiteral("canvas"));
                        root.insert(QStringLiteral("canvas"), canvases.first());
                    }
                    else
                    {
                        QJsonArray children;
                        for (const QJsonObject &c : canvases)
                        {
                            QJsonObject node;
                            node.insert(QStringLiteral("kind"), QStringLiteral("canvas"));
                            node.insert(QStringLiteral("canvas"), c);
                            children.append(node);
                        }
                        root = QJsonObject();
                        root.insert(QStringLiteral("kind"), QStringLiteral("group"));
                        root.insert(QStringLiteral("children"), children);
                    }
                    if (!renderer.isEmpty())
                        root.insert(QStringLiteral("renderer"), renderer);
                    pageJson.insert(QStringLiteral("root"), root);
                    pages.replace(cur, pageJson);
                    m_document.insert(QStringLiteral("pages"), pages);
                }
            }
        }
    }
    acceptChannelDropToQwt(page, datasetId, table, column, targetSubplotId);
}

void PlotEditorWidget::installQwtDropHandlers(qwtplot::QwtSubplotPage *page)
{
    if (!page)
        return;
    page->setDropAcceptor([](const QMimeData *mime) { return canAcceptDrop(mime); });
    // 落点在空白 dock 区：新建 subplot。
    page->setDropHandler(
        [this](const QMimeData *mime, qwtplot::QwtSubplotPage *target) { handleQwtDrop(mime, target, QString()); });
    // 落点在已有 subplot：同源叠加、异源新建；series_mime 同时从源画布移除。
    page->setSubplotDropHandler([this](const QMimeData *mime, qwtplot::QwtSubplotWidget *target) {
        if (!target)
            return;
        for (auto *p : m_qwtPages)
        {
            if (!p)
                continue;
            const QString id = p->subplotIdOf(target);
            if (!id.isEmpty())
            {
                handleQwtDrop(mime, p, id);
                return;
            }
        }
    });
}

void PlotEditorWidget::acceptChannelDropToQwt(qwtplot::QwtSubplotPage *page, int datasetId, const QString &table,
                                              const QString &column, const QString &targetSubplotId)
{
    const int cur = currentPlotPage();
    if (cur < 0 || cur >= m_qwtPages.size() || m_qwtPages.at(cur) != page || datasetId < 0 || table.isEmpty() ||
        column.isEmpty())
        return;
    QJsonArray pages = m_document.value(QStringLiteral("pages")).toArray();
    if (cur >= pages.size())
        return;
    QJsonObject pageJson = pages.at(cur).toObject();
    QJsonObject root = pageJson.value(QStringLiteral("root")).toObject();
    const QString qualified = table + QLatin1Char('.') + column;
    const QString origin = QString::number(datasetId);

    QVector<QJsonObject> canvases;
    if (root.value(QStringLiteral("kind")).toString() == QStringLiteral("canvas"))
        canvases.append(root.value(QStringLiteral("canvas")).toObject());
    else
        for (const QJsonValue &child : root.value(QStringLiteral("children")).toArray())
            if (child.toObject().value(QStringLiteral("kind")).toString() == QStringLiteral("canvas"))
                canvases.append(child.toObject().value(QStringLiteral("canvas")).toObject());

    int overlay = -1;
    if (!targetSubplotId.isEmpty())
        for (int i = 0; i < canvases.size(); ++i)
        {
            const QString id = canvases.at(i).value(QStringLiteral("id")).toString();
            const QString fallback = QStringLiteral("c%1").arg(i + 1);
            if (id == targetSubplotId || (id.isEmpty() && fallback == targetSubplotId))
            {
                overlay = i;
                break;
            }
        }
    if (overlay >= 0)
    {
        QJsonObject canvas = canvases.at(overlay);
        const QString bound = canvas.value(QStringLiteral("datasetOrigin")).toString();
        if (!bound.isEmpty() && bound != origin)
            overlay = -1; // 异源不串源，新建 subplot
        else
        {
            QJsonArray channels = canvas.value(QStringLiteral("channels")).toArray();
            if (!channels.contains(qualified))
                channels.append(qualified);
            canvas.insert(QStringLiteral("channels"), channels);
            if (bound.isEmpty())
                canvas.insert(QStringLiteral("datasetOrigin"), origin);
            canvases[overlay] = canvas;
        }
    }
    if (overlay < 0)
    {
        QJsonObject canvas;
        canvas.insert(QStringLiteral("id"), QStringLiteral("c%1").arg(canvases.size() + 1));
        canvas.insert(QStringLiteral("viewType"), QStringLiteral("timeseries"));
        canvas.insert(QStringLiteral("title"), qualified);
        canvas.insert(QStringLiteral("datasetOrigin"), origin);
        QJsonArray channels;
        channels.append(qualified);
        canvas.insert(QStringLiteral("channels"), channels);
        canvases.append(canvas);
    }

    commitQwtCanvases(page, root, canvases, cur);
}

void PlotEditorWidget::acceptXYDropToQwt(qwtplot::QwtSubplotPage *page, int datasetId, const QString &table1,
                                         const QString &column1, const QString &table2, const QString &column2)
{
    const int cur = currentPlotPage();
    if (cur < 0 || cur >= m_qwtPages.size() || m_qwtPages.at(cur) != page || datasetId < 0 || table1.isEmpty() ||
        column1.isEmpty() || table2.isEmpty() || column2.isEmpty())
        return;
    QJsonArray pages = m_document.value(QStringLiteral("pages")).toArray();
    if (cur >= pages.size())
        return;
    const QJsonObject root = pages.at(cur).toObject().value(QStringLiteral("root")).toObject();
    QVector<QJsonObject> canvases;
    if (root.value(QStringLiteral("kind")).toString() == QStringLiteral("canvas"))
        canvases.append(root.value(QStringLiteral("canvas")).toObject());
    else
        for (const QJsonValue &child : root.value(QStringLiteral("children")).toArray())
            if (child.toObject().value(QStringLiteral("kind")).toString() == QStringLiteral("canvas"))
                canvases.append(child.toObject().value(QStringLiteral("canvas")).toObject());

    const QString q1 = table1 + QLatin1Char('.') + column1;
    const QString q2 = table2 + QLatin1Char('.') + column2;
    QJsonObject canvas;
    canvas.insert(QStringLiteral("id"), QStringLiteral("c%1").arg(canvases.size() + 1));
    canvas.insert(QStringLiteral("viewType"), QStringLiteral("xy"));
    canvas.insert(QStringLiteral("title"), QStringLiteral("%1 / %2").arg(q1, q2));
    canvas.insert(QStringLiteral("datasetOrigin"), QString::number(datasetId));
    QJsonArray channels;
    channels.append(q1);
    channels.append(q2);
    canvas.insert(QStringLiteral("channels"), channels);
    canvases.append(canvas);
    commitQwtCanvases(page, root, canvases, cur);
}

void PlotEditorWidget::onLegendContextMenu(int pageIndex, const QString &subplotId, const QString &key,
                                           const QPoint &globalPos)
{
    if (!m_contextMenuHandler || m_rebuilding)
        return;
    std::vector<base::IAction> actions;
    base::IAction recolor;
    recolor.id = QStringLiteral("plot.legendRecolor");
    recolor.label = QStringLiteral("切换曲线颜色");
    recolor.run = [this, pageIndex, subplotId] { recolorQwtCanvas(pageIndex, subplotId); };
    actions.push_back(std::move(recolor));

    base::IAction remove;
    remove.id = QStringLiteral("plot.legendRemove");
    remove.label = QStringLiteral("移除曲线");
    remove.run = [this, pageIndex, subplotId, key] { removeQwtSeries(pageIndex, subplotId, key); };
    actions.push_back(std::move(remove));
    m_contextMenuHandler(globalPos, std::move(actions));
}

void PlotEditorWidget::onQwtSubplotTitleChanged(int pageIndex, const QString &subplotId, const QString &title)
{
    if (m_rebuilding || pageIndex < 0 || pageIndex >= m_qwtPages.size())
        return;
    QJsonArray pages = m_document.value(QStringLiteral("pages")).toArray();
    if (pageIndex >= pages.size())
        return;
    QJsonObject pageJson = pages.at(pageIndex).toObject();
    QJsonObject root = pageJson.value(QStringLiteral("root")).toObject();
    QVector<QJsonObject> canvases = qwtCanvasesOf(root);
    bool changed = false;
    for (int ci = 0; ci < canvases.size(); ++ci)
    {
        if (qwtCanvasId(canvases.at(ci), ci) != subplotId)
            continue;
        QJsonObject canvas = canvases.at(ci);
        canvas.insert(QStringLiteral("title"), title);
        canvases[ci] = canvas;
        changed = true;
        break;
    }
    if (!changed)
        return;
    // 标题已在工具栏即时生效，直接回写文档，不重建页面（避免打断全屏与焦点）。
    if (root.value(QStringLiteral("kind")).toString() == QStringLiteral("canvas"))
        root.insert(QStringLiteral("canvas"), canvases.first());
    else
    {
        QJsonArray children;
        for (const QJsonObject &canvas : canvases)
        {
            QJsonObject node;
            node.insert(QStringLiteral("kind"), QStringLiteral("canvas"));
            node.insert(QStringLiteral("canvas"), canvas);
            children.append(node);
        }
        root.insert(QStringLiteral("children"), children);
    }
    pageJson.insert(QStringLiteral("root"), root);
    pages.replace(pageIndex, pageJson);
    m_document.insert(QStringLiteral("pages"), pages);
    refreshDockStateToDocument();
    markDirty(true);
}

void PlotEditorWidget::onQwtSubplotCloseRequested(int pageIndex, const QString &subplotId)
{
    if (m_rebuilding || pageIndex < 0 || pageIndex >= m_qwtPages.size())
        return;
    QJsonArray pages = m_document.value(QStringLiteral("pages")).toArray();
    if (pageIndex >= pages.size())
        return;
    QJsonObject pageJson = pages.at(pageIndex).toObject();
    QJsonObject root = pageJson.value(QStringLiteral("root")).toObject();
    QVector<QJsonObject> canvases = qwtCanvasesOf(root);
    bool found = false;
    for (int ci = 0; ci < canvases.size(); ++ci)
        if (qwtCanvasId(canvases.at(ci), ci) == subplotId)
        {
            canvases.removeAt(ci);
            found = true;
            break;
        }
    if (!found)
        return;
    refreshDockStateToDocument(); // 记录关闭后的 ADS 布局，再按新画布集重建
    commitQwtCanvases(m_qwtPages.at(pageIndex), root, canvases, pageIndex);
}

void PlotEditorWidget::onQwtSubplotSplit(int pageIndex, const QString &sourceId, const QString &newId)
{
    if (m_rebuilding || pageIndex < 0 || pageIndex >= m_qwtPages.size())
        return;
    QJsonArray pages = m_document.value(QStringLiteral("pages")).toArray();
    if (pageIndex >= pages.size())
        return;
    QJsonObject pageJson = pages.at(pageIndex).toObject();
    QJsonObject root = pageJson.value(QStringLiteral("root")).toObject();
    QVector<QJsonObject> canvases = qwtCanvasesOf(root);
    int insertAt = canvases.size();
    QString title;
    for (int ci = 0; ci < canvases.size(); ++ci)
        if (qwtCanvasId(canvases.at(ci), ci) == sourceId)
        {
            insertAt = ci + 1;
            title = canvases.at(ci).value(QStringLiteral("title")).toString();
            break;
        }
    QJsonObject canvas;
    canvas.insert(QStringLiteral("id"), newId);
    canvas.insert(QStringLiteral("title"), title.isEmpty() ? QStringLiteral("子图") : title);
    canvas.insert(QStringLiteral("viewType"), QStringLiteral("timeseries"));
    canvases.insert(insertAt, canvas);
    refreshDockStateToDocument(); // ADS 已完成拆分，先存布局再重建页面
    commitQwtCanvases(m_qwtPages.at(pageIndex), root, canvases, pageIndex);
}

void PlotEditorWidget::recolorQwtCanvas(int pageIndex, const QString &subplotId)
{
    if (pageIndex < 0 || pageIndex >= m_qwtPages.size())
        return;
    QJsonArray pages = m_document.value(QStringLiteral("pages")).toArray();
    if (pageIndex >= pages.size())
        return;
    QJsonObject pageJson = pages.at(pageIndex).toObject();
    QJsonObject root = pageJson.value(QStringLiteral("root")).toObject();
    QVector<QJsonObject> canvases = qwtCanvasesOf(root);
    static const QStringList palette{QStringLiteral("#4fc3ff"), QStringLiteral("#ffaa00"), QStringLiteral("#55ff88"),
                                     QStringLiteral("#ff6b81"), QStringLiteral("#c792ea"), QStringLiteral("#ffd866"),
                                     QStringLiteral("#26d0ce"), QStringLiteral("#ff9f43")};
    for (int ci = 0; ci < canvases.size(); ++ci)
    {
        if (qwtCanvasId(canvases.at(ci), ci) != subplotId)
            continue;
        QJsonObject canvas = canvases.at(ci);
        const QString current = canvas.value(QStringLiteral("ink")).toString();
        const int idx = palette.indexOf(current);
        canvas.insert(QStringLiteral("ink"), palette.at((idx + 1) % palette.size()));
        canvases[ci] = canvas;
        commitQwtCanvases(m_qwtPages.at(pageIndex), root, canvases, pageIndex);
        return;
    }
}

void PlotEditorWidget::removeQwtSeries(int pageIndex, const QString &subplotId, const QString &key)
{
    if (pageIndex < 0 || pageIndex >= m_qwtPages.size())
        return;
    QJsonArray pages = m_document.value(QStringLiteral("pages")).toArray();
    if (pageIndex >= pages.size())
        return;
    QJsonObject pageJson = pages.at(pageIndex).toObject();
    QJsonObject root = pageJson.value(QStringLiteral("root")).toObject();
    QVector<QJsonObject> canvases = qwtCanvasesOf(root);
    for (int ci = 0; ci < canvases.size(); ++ci)
    {
        if (qwtCanvasId(canvases.at(ci), ci) != subplotId)
            continue;
        QJsonObject canvas = canvases.at(ci);
        QJsonArray channels = canvas.value(QStringLiteral("channels")).toArray();
        // XY 曲线 key 为 "第一列 / 第二列"，移除该画布的两个通道；普通曲线移除同名通道。
        if (key.contains(QStringLiteral(" / ")))
            channels = QJsonArray();
        else
            for (int i = 0; i < channels.size(); ++i)
                if (channels.at(i).toString() == key)
                {
                    channels.removeAt(i);
                    break;
                }
        if (channels.isEmpty())
            canvases.removeAt(ci);
        else
        {
            canvas.insert(QStringLiteral("channels"), channels);
            canvases[ci] = canvas;
        }
        commitQwtCanvases(m_qwtPages.at(pageIndex), root, canvases, pageIndex);
        return;
    }
}

void PlotEditorWidget::commitQwtCanvases(qwtplot::QwtSubplotPage *page, const QJsonObject &root,
                                         const QVector<QJsonObject> &canvases, int pageIndex)
{
    QJsonObject nextRoot = root;
    const QString renderer = nextRoot.value(QStringLiteral("renderer")).toString();
    if (canvases.size() == 1)
    {
        nextRoot.insert(QStringLiteral("kind"), QStringLiteral("canvas"));
        nextRoot.insert(QStringLiteral("canvas"), canvases.first());
    }
    else
    {
        QJsonArray children;
        for (const QJsonObject &canvas : canvases)
        {
            QJsonObject node;
            node.insert(QStringLiteral("kind"), QStringLiteral("canvas"));
            node.insert(QStringLiteral("canvas"), canvas);
            children.append(node);
        }
        nextRoot = QJsonObject();
        nextRoot.insert(QStringLiteral("kind"), QStringLiteral("group"));
        nextRoot.insert(QStringLiteral("children"), children);
    }
    if (!renderer.isEmpty())
        nextRoot.insert(QStringLiteral("renderer"), renderer);
    QJsonArray pages = m_document.value(QStringLiteral("pages")).toArray();
    QJsonObject pageJson = pages.at(pageIndex).toObject();
    pageJson.insert(QStringLiteral("root"), nextRoot);
    pages.replace(pageIndex, pageJson);
    m_document.insert(QStringLiteral("pages"), pages);

    pushDocumentUndo();
    renderDocument(m_document);
    refreshDockStateToDocument();
    setCurrentPlotPage(pageIndex);
    markDirty(true);
    Q_UNUSED(page)
}

void PlotEditorWidget::refreshDockStateToDocument()
{
    QJsonArray pages = m_document.value(QStringLiteral("pages")).toArray();
    bool changed = false;
    for (int i = 0; i < pages.size() && i < m_qwtPages.size(); ++i)
    {
        auto *qp = m_qwtPages.at(i);
        if (!qp)
            continue;
        QJsonObject page = pages.at(i).toObject();
        QJsonObject layout = page.value(QStringLiteral("layout")).toObject();
        const QString state = QString::fromLatin1(qp->saveDockState().toBase64());
        if (layout.value(QStringLiteral("dockState")).toString() != state)
        {
            layout.insert(QStringLiteral("dockState"), state);
            page.insert(QStringLiteral("layout"), layout);
            pages.replace(i, page);
            changed = true;
        }
    }
    if (changed)
        m_document.insert(QStringLiteral("pages"), pages);
}

int PlotEditorWidget::plotPageCount() const { return m_qwtPages.size(); }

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

QWidget *PlotEditorWidget::currentPrimaryView() const
{
    // fastplot 退役后所有图表均绘制在 Qwt 画布上，不再有独立的仪表主视图部件。
    return nullptr;
}

int PlotEditorWidget::currentSampleCount() const
{
    if (auto *qp = currentQwtPage())
    {
        for (auto *sub : qp->subplots())
        {
            if (const qwtplot::QwtChartSpec *spec = sub->chartSpec())
                return static_cast<int>(qMax(spec->x.size(), spec->y.size()));
            const QStringList keys = sub->seriesKeys();
            if (!keys.isEmpty())
                return sub->seriesSize(keys.first());
        }
        return 0;
    }
    return 0;
}

void PlotEditorWidget::reloadDocument() { renderDocument(m_document); }

void PlotEditorWidget::loadDocument(const QJsonObject &document)
{
    // 未落盘文档（untitled:）没有磁盘内容，初始文档由 provider 注入；语义与 loadFrom
    // 读到合法 JSON 后一致：接管内容、整页重渲染、清脏态。
    m_document = document;
    renderDocument(m_document);
    markDirty(false);
}

void PlotEditorWidget::setLoadError(const QString &message)
{
    m_loadError = message;
    if (!m_loadErrorLabel)
        return;
    m_loadErrorLabel->setText(message);
    m_loadErrorLabel->setVisible(!message.isEmpty());
}

// ---- 播放组：会话级时间游标（迁入的老 GUI 能力，纯逻辑无老门面）----
void PlotEditorWidget::setPlaybackRange(double lo, double hi)
{
    m_playback->setRange(lo, hi);
    m_timeline->setVisible(hi > lo);
}
void PlotEditorWidget::play() { m_playback->play(); }
void PlotEditorWidget::pause() { m_playback->pause(); }
void PlotEditorWidget::togglePlay() { m_playback->togglePlay(); }
void PlotEditorWidget::setCurrentTime(double t) { m_playback->setCurrentTime(t); }
void PlotEditorWidget::stepForward() { m_playback->setCurrentTime(m_playback->currentTime() + m_playback->step()); }
void PlotEditorWidget::setLooping(bool looping) { m_playback->setLooping(looping); }
void PlotEditorWidget::setPlaybackRate(double rate) { m_playback->setRate(rate); }
bool PlotEditorWidget::isPlaying() const { return m_playback->isPlaying(); }
bool PlotEditorWidget::isLooping() const { return m_playback->isLooping(); }

// 播放范围按当前样本的 X 首末接线：范围不来自数据，"播放"就没有可扫过的时间轴。
// 样本不足两点（空页/仪表页）时置零宽范围——时间条隐藏，播放头熄灭，命令层据此给原因。
void PlotEditorWidget::syncPlaybackRange()
{
    if (!m_playback)
        return;
    if (m_sampleX.size() < 2)
    {
        m_playback->setRangeAndCurrentTime(0.0, 0.0, 0.0);
    }
    else
    {
        m_playback->setRangeAndCurrentTime(m_sampleX.first(), m_sampleX.last(), m_sampleX.first());
    }
    if (m_timeline)
        m_timeline->setVisible(hasPlaybackRange());
    applyPlayheadToPages();
}

bool PlotEditorWidget::hasPlaybackRange() const
{
    return m_playback && m_playback->rangeMax() > m_playback->rangeMin();
}

void PlotEditorWidget::applyPlayheadToPages()
{
    const double t = m_playback ? m_playback->currentTime() : 0.0;
    const bool active = hasPlaybackRange();
    m_qwtPlayhead = t;
    m_qwtPlayheadActive = active;
    for (auto *qp : m_qwtPages)
        if (qp)
            qp->setPlayhead(t, active);
}

QObject *PlotEditorWidget::playbackEngine() const { return m_playback; }

bool PlotEditorWidget::playheadActive() const { return currentQwtPage() ? m_qwtPlayheadActive : false; }

double PlotEditorWidget::playheadTime() const { return currentQwtPage() ? m_qwtPlayhead : 0.0; }

// ---- 视图撤销（迁入的 ViewState 能力，按页维护视口范围历史）----
void PlotEditorWidget::recordViewState()
{
    auto *qp = currentQwtPage();
    if (!qp)
        return;
    const int cur = currentPlotPage();
    const QVector<qwtplot::QwtSubplotWidget *> subs = qp->subplots();
    if (cur >= 0 && cur < m_viewStates.size() && !subs.isEmpty())
    {
        const QRectF r = subs.first()->viewRect();
        m_viewStates[cur]->record({r.left(), r.right(), r.top(), r.bottom()});
    }
}

bool PlotEditorWidget::canUndoView() const
{
    const int cur = currentPlotPage();
    return cur >= 0 && cur < m_viewStates.size() && m_viewStates.at(cur)->canUndo();
}

bool PlotEditorWidget::undoViewState()
{
    const int cur = currentPlotPage();
    if (cur < 0 || cur >= m_viewStates.size())
        return false;
    auto *qp = currentQwtPage();
    if (!qp)
        return false;
    ViewState::Range r;
    if (!m_viewStates[cur]->takeUndo(&r))
        return false;
    for (auto *sub : qp->subplots())
    {
        sub->setXRange(r.xLo, r.xHi);
        sub->setYRange(r.yLo, r.yHi);
    }
    return true;
}

// ---- 工作区快照撤销：整文档 QJsonObject 栈（对位老 WorkspaceHistory，纯契约内）----
void PlotEditorWidget::pushDocumentUndo()
{
    if (m_documentUndo.size() >= 64)
        m_documentUndo.removeFirst();
    m_documentUndo.append(m_document); // QJsonObject 隐式共享，浅拷贝安全
}

bool PlotEditorWidget::canUndoDocument() const { return !m_documentUndo.isEmpty(); }

bool PlotEditorWidget::undoDocument()
{
    if (m_documentUndo.isEmpty())
        return false;
    m_document = m_documentUndo.takeLast();
    const auto cur = qBound(0, currentPlotPage(), m_document.value(QStringLiteral("pages")).toArray().size() - 1);
    renderDocument(m_document); // 内部 guard 屏蔽重建期事件过滤器
    setCurrentPlotPage(cur);
    markDirty(true);
    return true;
}

// ---- 网格选择弹窗（迁入的 GridPickPopup 能力）----
void PlotEditorWidget::pickGridLayout()
{
    int rows = 1, cols = 1;
    // 从当前页 subplot 数反推一个近似规格作为弹窗初值。
    if (auto *qp = currentQwtPage())
    {
        const int n = qMax(1, qp->subplotCount());
        cols = qMax(1, static_cast<int>(qCeil(qSqrt(static_cast<double>(n)))));
        rows = qMax(1, (n + cols - 1) / cols);
    }
    if (execGridPick(m_theme, this, QCursor::pos(), rows, cols, &rows, &cols))
        setGridLayout(rows, cols);
}

bool PlotEditorWidget::eventFilter(QObject *watched, QEvent *event)
{
    // 重建期间旧页容器正在析构，一律放行事件，避免访问失效对象。
    if (m_rebuilding)
        return QWidget::eventFilter(watched, event);
    // Qwt/ADS 页与其画布：按住 X / Y 键切换单轴缩放锁定（PlotJuggler 4 交互）；
    // Ctrl+左键 = A/B 测量，Shift+左键 = 时间书签，Esc = 清除 A/B（与老 fastplot 手势一致）。
    const bool qwtWatched = qobject_cast<qwtplot::QwtSubplotPage *>(watched) ||
                            qobject_cast<qwtplot::QwtSubplotWidget *>(watched) ||
                            (watched && qobject_cast<qwtplot::QwtSubplotWidget *>(watched->parent()));
    if (qwtWatched)
    {
        if (event->type() == QEvent::KeyPress || event->type() == QEvent::KeyRelease)
        {
            auto *k = static_cast<QKeyEvent *>(event);
            if (k->key() == Qt::Key_X || k->key() == Qt::Key_Y)
            {
                const char lock = (event->type() == QEvent::KeyPress) ? (k->key() == Qt::Key_X ? 'x' : 'y') : 0;
                setZoomAxisLock(lock);
                return true;
            }
            if (event->type() == QEvent::KeyPress && k->key() == Qt::Key_Escape && abEnabled())
            {
                toggleAB(); // 已开启则清除
                return true;
            }
        }
        else if (event->type() == QEvent::MouseButtonPress)
        {
            auto *m = static_cast<QMouseEvent *>(event);
            if (m->button() == Qt::LeftButton)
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
        return QWidget::eventFilter(watched, event);
    }
    return QWidget::eventFilter(watched, event);
}

// 右键上下文菜单（全 UI 统一机制）：菜单项是视图内部行为（对位老架构 AxesView），
// 组装成 base::IAction[] 交给组合根注入的 handler，经 IContextMenuService 弹
// ContextView widget + ActionBar（基准 getActions() 自定义 delegate 形态），不再各自 QMenu::exec。
void PlotEditorWidget::contextMenuEvent(QContextMenuEvent *event)
{
    if (m_rebuilding)
        return;
    if (!m_contextMenuHandler)
        return; // 未注入 handler 时不弹菜单（由组合根统一装配）

    // 右键拆分要作用于光标所在的 subplot（PJ4 语义），而非整页补空坐标系。
    m_contextMenuSubplotId = QString();
    if (auto *qp = currentQwtPage())
    {
        m_contextMenuSubplotId = qp->subplotIdAtGlobal(event->globalPos());
        if (m_contextMenuSubplotId.isEmpty())
            m_contextMenuSubplotId = qp->activeSubplotId();
    }

    std::vector<base::IAction> actions;
    auto add = [&actions](const QString &label, std::function<void()> slot, const QString &id) {
        base::IAction a;
        a.id = id;
        a.label = label;
        a.run = std::move(slot);
        actions.push_back(std::move(a));
    };
    add(QStringLiteral("A/B 测量"), [this] { toggleAB(); }, QStringLiteral("plot.toggleAB"));
    add(QStringLiteral("时间书签"), [this] { addBookmark(); }, QStringLiteral("plot.addBookmark"));
    add(QStringLiteral("放大"), [this] { zoomIn(); }, QStringLiteral("plot.zoomIn"));
    add(QStringLiteral("缩小"), [this] { zoomOut(); }, QStringLiteral("plot.zoomOut"));
    add(QStringLiteral("自适应"), [this] { autoScale(); }, QStringLiteral("plot.autoScale"));
    add(QStringLiteral("撤销视图"), [this] { undoViewState(); }, QStringLiteral("plot.undoViewState"));
    add(QStringLiteral("网格布局…"), [this] { pickGridLayout(); }, QStringLiteral("plot.pickGridLayout"));
    add(QStringLiteral("左右拆分"), [this] { splitHorizontal(); }, QStringLiteral("plot.splitHorizontal"));
    add(QStringLiteral("上下拆分"), [this] { splitVertical(); }, QStringLiteral("plot.splitVertical"));
    add(QStringLiteral("新建页"), [this] { newPage(); }, QStringLiteral("plot.newPage"));
    add(QStringLiteral("删除页"), [this] { closeCurrentPage(); }, QStringLiteral("plot.closeCurrentPage"));
    m_contextMenuHandler(event->globalPos(), std::move(actions));
}

// ---- 显示组 ----
// ---- 拖放接收端（PJ4 第一手势）：文档 JSON 层落地，与渲染器无关 ----

bool PlotEditorWidget::canAcceptDrop(const QMimeData *mime)
{
    return dataengine::channel_mime::decode(mime).valid || dataengine::channel_mime::decodeColumns(mime).valid ||
           dataengine::series_mime::decode(mime).valid;
}

void PlotEditorWidget::dragEnterEvent(QDragEnterEvent *event)
{
    if (canAcceptDrop(event->mimeData()))
        event->acceptProposedAction();
    else
        event->ignore();
}

void PlotEditorWidget::dragMoveEvent(QDragMoveEvent *event)
{
    if (canAcceptDrop(event->mimeData()))
        event->acceptProposedAction();
    else
        event->ignore();
}

int PlotEditorWidget::canvasIndexAt(const QPoint &widgetPos) const
{
    auto *qp = currentQwtPage();
    if (!qp)
        return -1;
    const QPoint local = qp->mapFrom(this, widgetPos);
    const QVector<qwtplot::QwtSubplotWidget *> subs = qp->subplots();
    for (int i = 0; i < subs.size(); ++i)
        if (subs.at(i)->rect().contains(subs.at(i)->mapFrom(qp, local)))
            return i;
    return -1;
}

void PlotEditorWidget::dropEvent(QDropEvent *event)
{
    const QMimeData *mime = event->mimeData();
    auto *qp = currentQwtPage();
    if (!qp)
    {
        event->ignore();
        return;
    }
    // 落点先经 ADS 页坐标换算再命中 subplot；不向子页二次派发 QDropEvent，
    // 否则未被 accept 的事件会沿父链冒泡回本函数形成递归。
    // 真实拖到 subplot/空白 dock 区的事件由页与画布注入的 handler 直接处理。
    const QPoint local = qp->mapFrom(this, event->position().toPoint());
    QString targetId;
    for (auto *sub : qp->subplots())
        if (sub->rect().contains(sub->mapFrom(qp, local)))
        {
            targetId = qp->subplotIdOf(sub);
            break;
        }
    handleQwtDrop(mime, qp, targetId);
    event->acceptProposedAction();
}

void PlotEditorWidget::setGridVisible(bool visible)
{
    m_displayGrid = visible;
    if (auto *qp = currentQwtPage())
        qp->setDisplayFlags(m_displayGrid, m_displayBox, m_displayLegend);
}

void PlotEditorWidget::setBoxVisible(bool visible)
{
    m_displayBox = visible;
    if (auto *qp = currentQwtPage())
        qp->setDisplayFlags(m_displayGrid, m_displayBox, m_displayLegend);
}

void PlotEditorWidget::setLegendVisible(bool visible)
{
    m_displayLegend = visible;
    if (auto *qp = currentQwtPage())
        qp->setDisplayFlags(m_displayGrid, m_displayBox, m_displayLegend);
}

// 读回当前视图的真实开关状态：没有活动页时一律 false（按钮就显示为未勾选）。
bool PlotEditorWidget::gridVisible() const { return currentQwtPage() ? m_displayGrid : false; }

bool PlotEditorWidget::boxVisible() const { return currentQwtPage() ? m_displayBox : false; }

bool PlotEditorWidget::legendVisible() const { return currentQwtPage() ? m_displayLegend : false; }

void PlotEditorWidget::autoScale()
{
    if (auto *qp = currentQwtPage())
        for (auto *sub : qp->subplots())
            sub->autoScale();
}

// ---- 交互组：视口导航用 setXRange/setYRange 实现 zoom/pan ----
void PlotEditorWidget::zoomIn()
{
    if (auto *qp = currentQwtPage())
    {
        for (auto *sub : qp->subplots())
            sub->zoomIn();
        recordViewState();
    }
}

void PlotEditorWidget::zoomOut()
{
    if (auto *qp = currentQwtPage())
    {
        for (auto *sub : qp->subplots())
            sub->zoomOut();
        recordViewState();
    }
}

void PlotEditorWidget::resetView()
{
    if (currentQwtPage())
    {
        autoScale();
        recordViewState(); // 恢复也是一次视图变化，撤销视图可回退到恢复前的范围
    }
}

// ---- 三态工具：pan 走 Panner 左键拖动；zoomIn/zoomOut 交给 Zoomer 左键框选 ----
void PlotEditorWidget::setTool(const QString &tool)
{
    m_tool = tool;
    for (auto *qp : m_qwtPages)
        if (qp)
            qp->setTool(tool);
}

void PlotEditorWidget::toggleAB()
{
    const int cur = currentPlotPage();
    if (cur < 0 || cur >= m_abStates.size())
        return;
    auto *qp = currentQwtPage();
    if (!qp)
        return;
    ABState &state = m_abStates[cur];
    if (state.enabled)
    {
        state.enabled = false;
        qp->setAB(0.0, 0.0, false);
        return;
    }
    const double t = hasPlaybackRange() ? m_playback->currentTime() : 0.0;
    const QVector<qwtplot::QwtSubplotWidget *> subs = qp->subplots();
    const double span = qMax(1e-9, subs.isEmpty() ? 1.0 : subs.first()->viewRect().width()) * 0.10;
    state.a = t - span * 0.5;
    state.b = t + span * 0.5;
    state.enabled = true;
    qp->setAB(state.a, state.b, true);
}

bool PlotEditorWidget::abEnabled() const
{
    const int cur = currentPlotPage();
    return cur >= 0 && cur < m_abStates.size() && m_abStates.at(cur).enabled;
}

void PlotEditorWidget::addBookmark()
{
    const int cur = currentPlotPage();
    if (cur < 0 || cur >= m_bookmarks.size())
        return;
    auto *qp = currentQwtPage();
    if (!qp)
        return;
    const double t = hasPlaybackRange() ? m_playback->currentTime() : 0.0;
    m_bookmarks[cur].append(QVariantMap{{QStringLiteral("t"), t},
                                        {QStringLiteral("label"), QStringLiteral("t=%1").arg(t, 0, 'f', 3)},
                                        {QStringLiteral("selected"), false}});
    QVector<double> times;
    for (const QVariant &v : m_bookmarks.at(cur))
        times.append(v.toMap().value(QStringLiteral("t")).toDouble());
    qp->setBookmarks(times);
}

int PlotEditorWidget::bookmarkCount() const
{
    const int cur = currentPlotPage();
    return cur >= 0 && cur < m_bookmarks.size() ? m_bookmarks.at(cur).size() : 0;
}

// ---- 页面组：操作文档 pages[] 后重渲染，脏标记置位 ----
void PlotEditorWidget::newPage()
{
    pushDocumentUndo();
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
    pushDocumentUndo();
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

// 布局组改的是文档里的空坐标系数（page.layout.extraAxes），不直接动 Figure：
// Figure 没有删除接口，只有把文档改了再整页重渲染，增删才落盘、重开还在。
static int pageCanvasCountOf(const QJsonObject &doc, int pageIndex)
{
    const QJsonArray pages = doc.value(QStringLiteral("pages")).toArray();
    if (pageIndex < 0 || pageIndex >= pages.size())
        return 0;
    const QJsonObject root = pages.at(pageIndex).toObject().value(QStringLiteral("root")).toObject();
    if (root.value(QStringLiteral("kind")).toString() == QStringLiteral("canvas"))
        return 1;
    int count = 0;
    for (const QJsonValue &child : root.value(QStringLiteral("children")).toArray())
        if (child.toObject().value(QStringLiteral("kind")).toString() == QStringLiteral("canvas"))
            ++count;
    return count;
}

// 写回当前页的 extraAxes；clamp 到 0 以上（数据画布自己已占格子）。
void PlotEditorWidget::setExtraAxesForPage(int pageIndex, int extraAxes)
{
    QJsonArray pages = m_document.value(QStringLiteral("pages")).toArray();
    if (pageIndex < 0 || pageIndex >= pages.size())
        return;
    QJsonObject page = pages.at(pageIndex).toObject();
    QJsonObject layout = page.value(QStringLiteral("layout")).toObject();
    const int next = qMax(0, extraAxes);
    if (layout.value(QStringLiteral("extraAxes")).toInt(0) == next)
        return;
    pushDocumentUndo();
    layout.insert(QStringLiteral("extraAxes"), next);
    // Qwt/ADS 页新增/删除 subplot 后旧 dockState 的 dock 数量不再匹配，重建时重算。
    if (pageIndex < m_qwtPages.size() && m_qwtPages.at(pageIndex))
        layout.remove(QStringLiteral("dockState"));
    page.insert(QStringLiteral("layout"), layout);
    pages.replace(pageIndex, page);
    m_document.insert(QStringLiteral("pages"), pages);
    renderDocument(m_document);
    refreshDockStateToDocument();
    setCurrentPlotPage(pageIndex);
    markDirty(true);
}

void PlotEditorWidget::addAxes()
{
    const int cur = currentPlotPage();
    if (cur < 0)
        return;
    const int extra = m_document.value(QStringLiteral("pages"))
                          .toArray()
                          .at(cur)
                          .toObject()
                          .value(QStringLiteral("layout"))
                          .toObject()
                          .value(QStringLiteral("extraAxes"))
                          .toInt(0);
    setExtraAxesForPage(cur, qMax(0, extra) + 1);
}

void PlotEditorWidget::removeAxes()
{
    const int cur = currentPlotPage();
    if (cur < 0)
        return;
    const int extra = m_document.value(QStringLiteral("pages"))
                          .toArray()
                          .at(cur)
                          .toObject()
                          .value(QStringLiteral("layout"))
                          .toObject()
                          .value(QStringLiteral("extraAxes"))
                          .toInt(0);
    if (extra <= 0)
        return; // 数据画布占的格子不由布局组删除
    setExtraAxesForPage(cur, extra - 1);
}

void PlotEditorWidget::setGridLayout(int rows, int cols)
{
    const int cur = currentPlotPage();
    if (cur < 0)
        return;
    // 整页划分成 rows×cols：数据画布先占格，差额由 extraAxes 补。
    setExtraAxesForPage(cur, rows * cols - pageCanvasCountOf(m_document, cur));
}

int PlotEditorWidget::axesCount() const
{
    auto *qp = currentQwtPage();
    return qp ? qp->subplotCount() : 0;
}

void PlotEditorWidget::splitQwtSubplot(Qt::Orientation orientation, const QString &preferredId)
{
    auto *qp = currentQwtPage();
    if (!qp)
        return;
    QString sourceId = preferredId.isEmpty() ? qp->activeSubplotId() : preferredId;
    if (sourceId.isEmpty())
        sourceId = qp->activeSubplotId();
    if (sourceId.isEmpty())
        return;
    // 与 PJ4 悬浮工具栏走同一条 splitSubplot → 文档回写链路。
    const QString newId = qp->splitSubplot(sourceId, orientation);
    if (!newId.isEmpty())
        onQwtSubplotSplit(currentPlotPage(), sourceId, newId);
}

void PlotEditorWidget::splitHorizontal()
{
    splitQwtSubplot(Qt::Horizontal, m_contextMenuSubplotId);
    m_contextMenuSubplotId.clear();
}

void PlotEditorWidget::splitVertical()
{
    splitQwtSubplot(Qt::Vertical, m_contextMenuSubplotId);
    m_contextMenuSubplotId.clear();
}

// ---- 图表类型组：改当前页 canvas 的 viewType 并重渲染 ----
void PlotEditorWidget::setChartType(const QString &kind)
{
    pushDocumentUndo();
    const int cur = currentPlotPage();
    QJsonArray pages = m_document.value(QStringLiteral("pages")).toArray();
    if (cur < 0 || cur >= pages.size() || kind.isEmpty())
        return;
    QJsonObject page = pages.at(cur).toObject();
    QJsonObject root = page.value(QStringLiteral("root")).toObject();
    // Qwt/ADS 页的画布可能是单 canvas 或 group.children[]，两种形态都要改到，
    // 否则 Ribbon 切图型对多 subplot 页无效。
    if (root.value(QStringLiteral("kind")).toString() == QStringLiteral("canvas"))
    {
        QJsonObject canvas = root.value(QStringLiteral("canvas")).toObject();
        canvas.insert(QStringLiteral("viewType"), kind);
        root.insert(QStringLiteral("canvas"), canvas);
    }
    else
    {
        QJsonArray children = root.value(QStringLiteral("children")).toArray();
        for (int i = 0; i < children.size(); ++i)
        {
            QJsonObject node = children.at(i).toObject();
            if (node.value(QStringLiteral("kind")).toString() == QStringLiteral("canvas"))
            {
                QJsonObject canvas = node.value(QStringLiteral("canvas")).toObject();
                canvas.insert(QStringLiteral("viewType"), kind);
                node.insert(QStringLiteral("canvas"), canvas);
                children.replace(i, node);
            }
        }
        root.insert(QStringLiteral("children"), children);
    }
    page.insert(QStringLiteral("root"), root);
    pages.replace(cur, page);
    m_document.insert(QStringLiteral("pages"), pages);
    renderDocument(m_document);
    setCurrentPlotPage(cur);
    markDirty(true);
}

// ---- 导出组：Qwt 画布导出 ----
bool PlotEditorWidget::exportPng(const QString &path)
{
    auto *qp = currentQwtPage();
    return qp && qp->grab().save(path);
}

bool PlotEditorWidget::exportCsv(const QString &path)
{
    // Qwt 侧曲线 CSV 导出待数据导出通道统一接入。
    return false;
}

bool PlotEditorWidget::screenshot(const QString &path)
{
    // 截图 = 原样抓当前画布（悬停读数、A-B 浮层等在画则拍下来）；
    // 要清干净出图用 exportPng，两者语义不同不共用实现。
    auto *qp = currentQwtPage();
    return qp && qp->grab().save(path);
}

QVector<PlotEditorWidget::SampleRef> PlotEditorWidget::resolveSamples(const QJsonObject &canvas)
{
    // 契约内数据接入：canvas 声明 datasetOrigin + channels，宿主注入 provider 后取真实通道。
    // 每条通道一条曲线：多通道画布不再只画第一条。
    const QString origin = canvas.value(QStringLiteral("datasetOrigin")).toString();
    const QJsonArray channels = canvas.value(QStringLiteral("channels")).toArray();
    if (m_dataProvider && !origin.isEmpty() && !channels.isEmpty())
    {
        QVector<SampleRef> resolved;
        resolved.reserve(channels.size());
        for (const QJsonValue &channel : channels)
        {
            const QString qualified = channel.toString();
            if (qualified.isEmpty())
                continue;
            const int dot = qualified.indexOf(QLatin1Char('.'));
            const QString table = dot > 0 ? qualified.left(dot) : qualified;
            const QString column = dot > 0 ? qualified.mid(dot + 1) : QString();
            ChannelData data = m_dataProvider(origin, table, column);
            if (!data.valid())
                continue;
            m_realData.push_back(std::move(data));
            const ChannelData &held = m_realData.back();
            resolved.push_back({held.time.constData(), held.value.constData(), held.time.size(), qualified});
        }
        if (!resolved.isEmpty())
            return resolved;
    }
    // 派生曲线：canvas.derived 声明 [{ source, filter, params, name }]，
    // 源通道经 DataProvider 取数后交给注入的 FilterOps.applySeries 计算。
    const QJsonArray derived = canvas.value(QStringLiteral("derived")).toArray();
    if (m_dataProvider && m_filterOps.valid() && !derived.isEmpty())
    {
        QVector<SampleRef> resolved;
        for (const QJsonValue &entryValue : derived)
        {
            const QJsonObject entry = entryValue.toObject();
            const QString source = entry.value(QStringLiteral("source")).toString();
            const QString filter = entry.value(QStringLiteral("filter")).toString();
            if (source.isEmpty() || filter.isEmpty())
                continue;
            const int dot = source.indexOf(QLatin1Char('.'));
            const QString table = dot > 0 ? source.left(dot) : source;
            const QString column = dot > 0 ? source.mid(dot + 1) : QString();
            ChannelData src = m_dataProvider(origin, table, column);
            if (!src.valid())
                continue;
            auto result =
                m_filterOps.applySeries(filter, entry.value(QStringLiteral("params")).toObject(), src.time, src.value);
            if (!result)
                continue;
            const QJsonArray times = result.value().value(QStringLiteral("time")).toArray();
            const QJsonArray values = result.value().value(QStringLiteral("value")).toArray();
            if (times.isEmpty() || times.size() != values.size())
                continue;
            ChannelData out;
            out.time.reserve(times.size());
            out.value.reserve(values.size());
            for (int i = 0; i < times.size(); ++i)
            {
                out.time.append(times.at(i).toDouble());
                out.value.append(values.at(i).toDouble());
            }
            const QString name = entry.value(QStringLiteral("name")).toString();
            m_realData.push_back(std::move(out));
            const ChannelData &held = m_realData.back();
            resolved.push_back({held.time.constData(), held.value.constData(), held.time.size(),
                                name.isEmpty() ? source + QStringLiteral("[") + filter + QLatin1Char(']') : name});
        }
        if (!resolved.isEmpty())
            return resolved;
    }
    return {{m_sampleX.constData(), m_sampleY.constData(), m_sampleX.size(), QStringLiteral("曲线 1")}};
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
    // 只写真实文件资源。untitled:/N.psplot 这类 scheme 资源没有磁盘位置（对位基准
    // Schemas.untitled 不能就地保存，必须先另存为），拦住它，不把假路径当文件写。
    if (path.isEmpty() || path.startsWith(QStringLiteral("untitled:")))
        return false;
    refreshDockStateToDocument();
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
