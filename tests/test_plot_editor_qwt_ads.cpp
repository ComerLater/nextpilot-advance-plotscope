// PlotEditor 的 Qwt/ADS 渲染路径契约：PJ4 拖放手势、link X、dockState 持久化与仪表回落。
#include "PlotEditorWidget.h"
#include "QwtSubplotPage.h"
#include "QwtSubplotWidget.h"
#include "ChannelMime.h"
#include "QwtSubplotToolbar.h"
#include "workbench/common/editor/editorInput.h"

#include "DockManager.h"
#include "DockWidget.h"

#include <QApplication>
#include <QContextMenuEvent>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMimeData>
#include <QMouseEvent>
#include <QPushButton>
#include <QTemporaryDir>

#include "doctest_compat.h"

namespace {

using namespace nextpilot::plotscope;
using namespace nextpilot::plotscope::workbench;
using namespace nextpilot::plotscope::plot;
using namespace nextpilot::plotscope::qwtplot;

IResourceEditorInput refFor(const QString &path)
{
    IResourceEditorInput ref;
    ref.resource = path;
    ref.label = path;
    return ref;
}

QJsonObject emptyQwtDocument()
{
    QJsonObject root;
    root.insert(QStringLiteral("renderer"), QStringLiteral("qwt-ads"));
    root.insert(QStringLiteral("kind"), QStringLiteral("group"));
    root.insert(QStringLiteral("children"), QJsonArray());

    QJsonObject page;
    page.insert(QStringLiteral("id"), QStringLiteral("p1"));
    page.insert(QStringLiteral("title"), QStringLiteral("页 1"));
    page.insert(QStringLiteral("root"), root);

    QJsonArray pages;
    pages.append(page);

    QJsonObject doc;
    doc.insert(QStringLiteral("version"), 1);
    doc.insert(QStringLiteral("pages"), pages);
    return doc;
}

QJsonObject twoSubplotDocument(int datasetId)
{
    QJsonObject doc = emptyQwtDocument();
    QJsonObject root =
        doc.value(QStringLiteral("pages")).toArray().first().toObject().value(QStringLiteral("root")).toObject();
    QJsonArray children;
    for (int i = 0; i < 2; ++i)
    {
        QJsonObject subplot;
        subplot.insert(QStringLiteral("id"), QStringLiteral("c%1").arg(i + 1));
        subplot.insert(QStringLiteral("chartType"), QStringLiteral("timeseries"));
        subplot.insert(QStringLiteral("title"), QStringLiteral("c%1").arg(i + 1));
        subplot.insert(QStringLiteral("datasetOrigin"), QString::number(datasetId));
        QJsonArray channels;
        channels.append(QStringLiteral("imu.%1").arg(i == 0 ? QStringLiteral("roll") : QStringLiteral("yaw")));
        subplot.insert(QStringLiteral("channels"), channels);
        QJsonObject node;
        node.insert(QStringLiteral("kind"), QStringLiteral("subplot"));
        node.insert(QStringLiteral("subplot"), subplot);
        children.append(node);
    }
    root.insert(QStringLiteral("children"), children);
    QJsonObject pageJson = doc.value(QStringLiteral("pages")).toArray().first().toObject();
    pageJson.insert(QStringLiteral("root"), root);
    QJsonArray pages;
    pages.append(pageJson);
    doc.insert(QStringLiteral("pages"), pages);
    return doc;
}

void dropMime(QWidget *widget, const QPoint &pos, QMimeData *mime)
{
    QDragEnterEvent enter(pos, Qt::CopyAction, mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(widget, &enter);
    QDropEvent drop(pos, Qt::CopyAction, mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(widget, &drop);
}

PlotEditorWidget::DataProvider demoProvider()
{
    return [](const QString &, const QString &table, const QString &column) {
        PlotEditorWidget::ChannelData data;
        data.time = {0.0, 1.0, 2.0};
        data.value = {0.0, 1.0, 0.0};
        Q_UNUSED(table)
        Q_UNUSED(column)
        return data;
    };
}

} // namespace

TEST_CASE("test plot editor qwt ads")
{
    static char _arg0[] = "test";
    static char *_argv[] = {_arg0};
    int _argc = 1;
    QApplication app(_argc, _argv);
    QTemporaryDir dir;
    CHECK(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("qwt.psplot"));

    // 空页显示投放引导占位；拖入首条通道后占位隐藏并新建 subplot。
    // 每次拖放落地都会重建文档视图，故句柄必须经 currentQwtPage() 重新取，不跨重建缓存。
    PlotEditorWidget widget(nullptr, refFor(path));
    widget.setDataProvider(demoProvider());
    widget.resize(900, 600);
    widget.show();
    QApplication::processEvents();
    widget.loadDocument(emptyQwtDocument());
    auto page = [&widget]() { return widget.currentQwtPage(); };
    auto sub = [&page](const QString &id) { return page() ? page()->subplotById(id) : nullptr; };
    REQUIRE(page() != nullptr);
    CHECK(page()->subplotCount() == 0);
    if (auto *placeholder = widget.findChild<QLabel *>(QStringLiteral("qwtSubplotPlaceholder")))
        CHECK(placeholder->isVisible());

    QMimeData m1;
    m1.setData(QString::fromLatin1(dataengine::channel_mime::type()),
               dataengine::channel_mime::encode(7, QStringLiteral("imu"), QStringLiteral("roll")).toUtf8());
    dropMime(&widget, QPoint(2, 2), &m1);
    REQUIRE(page() != nullptr);
    CHECK(page()->subplotCount() == 1);
    REQUIRE(sub(QStringLiteral("c1")) != nullptr);
    CHECK(sub(QStringLiteral("c1"))->seriesKeys().contains(QStringLiteral("imu.roll")));
    if (auto *placeholder = widget.findChild<QLabel *>(QStringLiteral("qwtSubplotPlaceholder")))
        CHECK(!placeholder->isVisible());

    // 同源通道落到已有 subplot：叠加而不新增。
    QMimeData m2;
    m2.setData(QString::fromLatin1(dataengine::channel_mime::type()),
               dataengine::channel_mime::encode(7, QStringLiteral("imu"), QStringLiteral("pitch")).toUtf8());
    const QPoint onSub = sub(QStringLiteral("c1"))->mapTo(&widget, sub(QStringLiteral("c1"))->rect().center());
    dropMime(&widget, onSub, &m2);
    REQUIRE(page() != nullptr);
    CHECK(page()->subplotCount() == 1);
    REQUIRE(sub(QStringLiteral("c1")) != nullptr);
    CHECK(sub(QStringLiteral("c1"))->seriesKeys().contains(QStringLiteral("imu.pitch")));
    CHECK(sub(QStringLiteral("c1"))->seriesSize(QStringLiteral("imu.roll")) == 3);

    // 异源通道落到已绑数据源的 subplot：另起 subplot，不串源。
    QMimeData m3;
    m3.setData(QString::fromLatin1(dataengine::channel_mime::type()),
               dataengine::channel_mime::encode(8, QStringLiteral("gps"), QStringLiteral("lat")).toUtf8());
    dropMime(&widget, onSub, &m3);
    REQUIRE(page() != nullptr);
    CHECK(page()->subplotCount() == 2);
    REQUIRE(sub(QStringLiteral("c2")) != nullptr);
    CHECK(sub(QStringLiteral("c2"))->seriesKeys().contains(QStringLiteral("gps.lat")));

    // link X：缩放一个 subplot 的 X 轴，同页其余 subplot 同步；关闭联动后互不影响。
    sub(QStringLiteral("c1"))->setXRange(1.0, 5.0);
    CHECK(qAbs(sub(QStringLiteral("c2"))->viewRect().left() - 1.0) < 1e-6);
    CHECK(qAbs(sub(QStringLiteral("c2"))->viewRect().right() - 5.0) < 1e-6);
    widget.setLinkX(false);
    sub(QStringLiteral("c1"))->setXRange(2.0, 6.0);
    CHECK(qAbs(sub(QStringLiteral("c2"))->viewRect().left() - 1.0) < 1e-6);
    widget.setLinkX(true);

    // 显示开关 / 工具 / 视图历史 / 播放头 / A/B / 书签在 Qwt 页上真实生效。
    widget.setGridVisible(false);
    widget.setBoxVisible(false);
    widget.setLegendVisible(true);
    CHECK(!widget.gridVisible());
    CHECK(!widget.boxVisible());
    CHECK(widget.legendVisible());
    CHECK(!sub(QStringLiteral("c1"))->gridVisible());
    CHECK(sub(QStringLiteral("c1"))->legendVisible());
    widget.setTool(QStringLiteral("zoomIn"));
    widget.setZoomAxisLock('x');
    CHECK(widget.tool() == QStringLiteral("zoomIn"));
    const double beforeZoom = sub(QStringLiteral("c1"))->viewRect().width();
    widget.zoomIn();
    CHECK(sub(QStringLiteral("c1"))->viewRect().width() < beforeZoom);
    CHECK(widget.canUndoView());
    CHECK(widget.undoViewState());
    widget.resetView();
    widget.setPlaybackRange(0.0, 10.0);
    widget.setCurrentTime(3.0);
    CHECK(widget.playheadActive());
    CHECK(qAbs(widget.playheadTime() - 3.0) < 1e-6);
    widget.toggleAB();
    CHECK(widget.abEnabled());
    widget.addBookmark();
    CHECK(widget.bookmarkCount() == 1);

    // ADS 布局持久化：saveDockState 进 page.layout.dockState，落盘重开还原 subplot 与曲线。
    CHECK(widget.save());
    QFile saved(path);
    REQUIRE(saved.open(QIODevice::ReadOnly));
    const QJsonObject written = QJsonDocument::fromJson(saved.readAll()).object();
    saved.close();
    const QJsonObject savedPage = written.value(QStringLiteral("pages")).toArray().first().toObject();
    CHECK(
        !savedPage.value(QStringLiteral("layout")).toObject().value(QStringLiteral("dockState")).toString().isEmpty());

    {
        PlotEditorWidget reopened(nullptr, refFor(path));
        reopened.setDataProvider(demoProvider());
        reopened.reloadDocument(); // 构造期 loadFrom 早于 provider 注入，需按真实通道重渲染
        reopened.resize(900, 600);
        reopened.show();
        QApplication::processEvents();
        auto *rp = reopened.currentQwtPage();
        REQUIRE(rp != nullptr);
        CHECK(rp->subplotCount() == 2);
        auto *c1 = rp->subplotById(QStringLiteral("c1"));
        auto *c2 = rp->subplotById(QStringLiteral("c2"));
        REQUIRE(c1 != nullptr);
        REQUIRE(c2 != nullptr);
        CHECK(c1->seriesKeys().contains(QStringLiteral("imu.roll")));
        CHECK(c1->seriesKeys().contains(QStringLiteral("imu.pitch")));
        CHECK(c2->seriesKeys().contains(QStringLiteral("gps.lat")));
        // link X / 显示开关是偏好而非文档状态：重开回到默认偏好。
        CHECK(reopened.gridVisible());
        CHECK(!reopened.legendVisible());
        CHECK(reopened.linkX());
        reopened.hide();
    }

    // series_mime 画布间移动曲线：从源画布移除并落到目标画布。
    {
        PlotEditorWidget mover(nullptr, refFor(QStringLiteral("untitled:move.psplot")));
        mover.setDataProvider(demoProvider());
        mover.resize(900, 600);
        mover.show();
        QApplication::processEvents();
        mover.loadDocument(twoSubplotDocument(7));
        auto mp = [&mover]() { return mover.currentQwtPage(); };
        REQUIRE(mp() != nullptr);
        REQUIRE(mp()->subplotCount() == 2);
        QMimeData sm;
        sm.setData(QString::fromLatin1(dataengine::series_mime::type()),
                   dataengine::series_mime::encode(0, QStringLiteral("imu.roll"), 7, QStringLiteral("imu"),
                                                   QStringLiteral("roll"), QStringLiteral("imu.roll"))
                       .toUtf8());
        const QPoint targetPos = mp()->subplotById(QStringLiteral("c2"))
                                     ->mapTo(&mover, mp()->subplotById(QStringLiteral("c2"))->rect().center());
        dropMime(&mover, targetPos, &sm);
        REQUIRE(mp() != nullptr);
        CHECK(mp()->subplotCount() == 2);
        CHECK(!mp()->subplotById(QStringLiteral("c1"))->seriesKeys().contains(QStringLiteral("imu.roll")));
        CHECK(mp()->subplotById(QStringLiteral("c2"))->seriesKeys().contains(QStringLiteral("imu.roll")));
        mover.hide();
    }

    // 右键拖两列新建 XY 图：第一列采样值作 X，第二列采样值作 Y。
    {
        // 线协议往返：双列编码不与单列互判，列归属不错位。
        QMimeData colsCheck;
        colsCheck.setData(QString::fromLatin1(dataengine::channel_mime::type()),
                          dataengine::channel_mime::encodeColumns(7, QStringLiteral("imu"), QStringLiteral("xsrc"),
                                                                  QStringLiteral("gps"), QStringLiteral("ysrc"))
                              .toUtf8());
        const auto c = dataengine::channel_mime::decodeColumns(&colsCheck);
        CHECK(c.valid);
        CHECK(c.datasetId == 7);
        CHECK(c.table1 == QStringLiteral("imu"));
        CHECK(c.column1 == QStringLiteral("xsrc"));
        CHECK(c.table2 == QStringLiteral("gps"));
        CHECK(c.column2 == QStringLiteral("ysrc"));
        CHECK(!dataengine::channel_mime::decode(&colsCheck).valid);

        PlotEditorWidget xy(nullptr, refFor(QStringLiteral("untitled:xy.psplot")));
        xy.resize(900, 600);
        xy.show();
        QApplication::processEvents();
        xy.setDataProvider([](const QString &, const QString &, const QString &column) {
            PlotEditorWidget::ChannelData data;
            data.time = {0.0, 1.0, 2.0};
            data.value =
                (column == QStringLiteral("xsrc")) ? QVector<double>{10.0, 20.0, 30.0} : QVector<double>{5.0, 6.0, 7.0};
            return data;
        });
        xy.loadDocument(emptyQwtDocument());
        QMimeData cols;
        cols.setData(QString::fromLatin1(dataengine::channel_mime::type()),
                     dataengine::channel_mime::encodeColumns(7, QStringLiteral("imu"), QStringLiteral("xsrc"),
                                                             QStringLiteral("imu"), QStringLiteral("ysrc"))
                         .toUtf8());
        QDragEnterEvent enter(QPoint(2, 2), Qt::CopyAction, &cols, Qt::RightButton, Qt::NoModifier);
        QApplication::sendEvent(&xy, &enter);
        CHECK(enter.isAccepted());
        QDropEvent drop(QPoint(2, 2), Qt::CopyAction, &cols, Qt::RightButton, Qt::NoModifier);
        QApplication::sendEvent(&xy, &drop);
        CHECK(drop.isAccepted());
        auto *xp = xy.currentQwtPage();
        REQUIRE(xp != nullptr);
        CHECK(xp->subplotCount() == 1);
        auto *sub = xp->subplotById(QStringLiteral("c1"));
        REQUIRE(sub != nullptr);
        CHECK(sub->seriesKeys().contains(QStringLiteral("imu.xsrc / imu.ysrc")));
        const QRectF rect = sub->viewRect();
        CHECK(qAbs(rect.left() - 10.0) < 1e-6);
        CHECK(qAbs(rect.right() - 30.0) < 1e-6);
        xy.hide();
    }

    // 仪表类不再回落 fastplot Instrument：12 种图表类型统一由 Qwt/ADS 承载，
    // 仪表在 Qwt 画布上挂 QwtChartItem 自绘。
    {
        QJsonObject doc = emptyQwtDocument();
        QJsonObject subplot;
        subplot.insert(QStringLiteral("id"), QStringLiteral("g1"));
        subplot.insert(QStringLiteral("chartType"), QStringLiteral("gauge"));
        QJsonObject node;
        node.insert(QStringLiteral("kind"), QStringLiteral("subplot"));
        node.insert(QStringLiteral("subplot"), subplot);
        QJsonArray children;
        children.append(node);
        QJsonObject root =
            doc.value(QStringLiteral("pages")).toArray().first().toObject().value(QStringLiteral("root")).toObject();
        root.insert(QStringLiteral("children"), children);
        QJsonObject pageJson = doc.value(QStringLiteral("pages")).toArray().first().toObject();
        pageJson.insert(QStringLiteral("root"), root);
        QJsonArray pages;
        pages.append(pageJson);
        doc.insert(QStringLiteral("pages"), pages);
        widget.loadDocument(doc);
        auto *gp = widget.currentQwtPage();
        REQUIRE(gp != nullptr);
        REQUIRE(gp->subplotById(QStringLiteral("g1")) != nullptr);
        CHECK(gp->subplotChartType(QStringLiteral("g1")) == QStringLiteral("gauge"));
        CHECK(gp->subplotById(QStringLiteral("g1"))->chartSpec() != nullptr);
    }

    // 12 种图表类型逐一在当前页切换，全部由 Qwt 页承载且渲染出对应 chartType 或曲线。
    {
        widget.setCurrentPlotPage(0);
        const QString kAllTypes[] = {
            QStringLiteral("timeseries"), QStringLiteral("xy"),      QStringLiteral("scatter"),
            QStringLiteral("traj3d"),     QStringLiteral("map"),     QStringLiteral("bar"),
            QStringLiteral("histogram"),  QStringLiteral("fft"),     QStringLiteral("surface3d"),
            QStringLiteral("horizon"),    QStringLiteral("compass"), QStringLiteral("gauge"),
        };
        for (const QString &kind : kAllTypes)
        {
            widget.setChartType(kind);
            auto *page = widget.currentQwtPage();
            REQUIRE(page != nullptr);
            REQUIRE(page->subplotCount() >= 1);
            QwtSubplotWidget *sub = page->subplots().first();
            if (kind == QStringLiteral("timeseries") || kind == QStringLiteral("xy") ||
                kind == QStringLiteral("scatter"))
                CHECK(sub->chartType().isEmpty());
            else
                CHECK(sub->chartType() == kind);
            page->grab(); // 强制真实绘制，抓绘制期悬空/除零
        }
        widget.setChartType(QStringLiteral("timeseries"));
    }

    // 图例项右键：改色与移除曲线落到文档 JSON。
    {
        PlotEditorWidget legend(nullptr, refFor(path));
        legend.setDataProvider(demoProvider());
        legend.resize(900, 600);
        legend.show();
        QApplication::processEvents();
        legend.loadDocument(twoSubplotDocument(7));
        auto *lp = legend.currentQwtPage();
        REQUIRE(lp != nullptr);
        CHECK(lp->subplotCount() == 2);

        // 捕获宿主弹菜单的 actions，模拟点选。
        std::vector<base::IAction> captured;
        legend.setContextMenuHandler(
            [&captured](const QPoint &, std::vector<base::IAction> actions) { captured = std::move(actions); });
        Q_EMIT lp->legendContextMenu(QStringLiteral("c1"), QStringLiteral("imu.roll"), QPoint(10, 10));
        REQUIRE(captured.size() == 2);
        CHECK(captured.at(0).label == QStringLiteral("切换曲线颜色"));
        CHECK(captured.at(1).label == QStringLiteral("移除曲线"));
        captured.at(0).run(); // 改色
        lp = legend.currentQwtPage();
        REQUIRE(lp != nullptr);
        CHECK(lp->subplotById(QStringLiteral("c1")) != nullptr);

        captured.clear();
        Q_EMIT lp->legendContextMenu(QStringLiteral("c1"), QStringLiteral("imu.roll"), QPoint(10, 10));
        REQUIRE(captured.size() == 2);
        captured.at(1).run(); // 移除曲线（c1 唯一通道，移除后只剩 c2）
        lp = legend.currentQwtPage();
        REQUIRE(lp != nullptr);
        CHECK(lp->subplotCount() == 1);
        CHECK(lp->subplotById(QStringLiteral("c2")) != nullptr);
        legend.hide();
    }

    // 派生曲线入口：注入 FilterOps 后，subplot.derived 声明经 applySeries 生成新曲线。
    {
        PlotEditorWidget derived(nullptr, refFor(QStringLiteral("untitled:derived.psplot")));
        derived.setDataProvider([](const QString &, const QString &, const QString &column) {
            PlotEditorWidget::ChannelData data;
            data.time = {0.0, 1.0, 2.0};
            data.value =
                (column == QStringLiteral("roll")) ? QVector<double>{1.0, 3.0, 5.0} : QVector<double>{0.0, 0.0, 0.0};
            return data;
        });
        bool applied = false;
        uischema::FilterOps ops;
        ops.list = [] { return QJsonArray(); };
        ops.describe = [](const QString &) -> contrib::Result<QJsonObject> { return QJsonObject(); };
        ops.applySeries = [&applied](const QString &id, const QJsonObject &, const QVector<double> &t,
                                     const QVector<double> &v) -> contrib::Result<QJsonObject> {
            if (id != QStringLiteral("scale2") || t.size() != v.size())
                return contrib::fail(QStringLiteral("enoent"), QStringLiteral("unsupported filter"));
            applied = true;
            QJsonArray times, values;
            for (int i = 0; i < t.size(); ++i)
            {
                times.append(t.at(i));
                values.append(v.at(i) * 2.0);
            }
            QJsonObject out;
            out.insert(QStringLiteral("time"), times);
            out.insert(QStringLiteral("value"), values);
            return out;
        };
        derived.setFilterOps(std::move(ops));

        QJsonObject doc = emptyQwtDocument();
        QJsonObject subplot;
        subplot.insert(QStringLiteral("id"), QStringLiteral("d1"));
        subplot.insert(QStringLiteral("chartType"), QStringLiteral("timeseries"));
        subplot.insert(QStringLiteral("datasetOrigin"), QStringLiteral("7"));
        QJsonArray derivedEntries;
        QJsonObject entry;
        entry.insert(QStringLiteral("source"), QStringLiteral("imu.roll"));
        entry.insert(QStringLiteral("filter"), QStringLiteral("scale2"));
        entry.insert(QStringLiteral("name"), QStringLiteral("roll_scaled"));
        derivedEntries.append(entry);
        subplot.insert(QStringLiteral("derived"), derivedEntries);
        QJsonArray channels;
        subplot.insert(QStringLiteral("channels"), channels);
        QJsonObject node;
        node.insert(QStringLiteral("kind"), QStringLiteral("subplot"));
        node.insert(QStringLiteral("subplot"), subplot);
        QJsonArray nodes;
        nodes.append(node);
        QJsonObject root =
            doc.value(QStringLiteral("pages")).toArray().first().toObject().value(QStringLiteral("root")).toObject();
        root.insert(QStringLiteral("children"), nodes);
        QJsonObject pageJson = doc.value(QStringLiteral("pages")).toArray().first().toObject();
        pageJson.insert(QStringLiteral("root"), root);
        QJsonArray pages;
        pages.append(pageJson);
        doc.insert(QStringLiteral("pages"), pages);

        derived.resize(900, 600);
        derived.show();
        QApplication::processEvents();
        derived.loadDocument(doc);
        auto *dp = derived.currentQwtPage();
        REQUIRE(dp != nullptr);
        auto *dsub = dp->subplotById(QStringLiteral("d1"));
        REQUIRE(dsub != nullptr);
        CHECK(applied);
        CHECK(dsub->seriesKeys().contains(QStringLiteral("roll_scaled")));
        const QRectF range = dsub->viewRect();
        CHECK(range.top() <= 2.0);     // 源值 1.0 翻倍
        CHECK(range.bottom() >= 10.0); // 源值 5.0 翻倍
        derived.hide();
    }

    widget.hide();
}

TEST_CASE("test plot editor qwt subplot toolbar document binding")
{
    static char _arg0[] = "test";
    static char *_argv[] = {_arg0};
    int _argc = 1;
    QApplication app(_argc, _argv);
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("toolbar.psplot"));

    PlotEditorWidget widget(nullptr, refFor(path));
    widget.setDataProvider(demoProvider());
    widget.resize(900, 600);
    widget.show();
    QApplication::processEvents();
    widget.loadDocument(twoSubplotDocument(7));
    auto page = [&widget]() { return widget.currentQwtPage(); };
    auto toolbarOf = [&page](const QString &id) {
        auto *d = page() ? page()->dockManager()->dockWidgetsMap().value(id) : nullptr;
        return d ? d->findChild<QwtSubplotToolbar *>() : nullptr;
    };
    REQUIRE(page() != nullptr);
    CHECK(page()->subplotCount() == 2);

    auto *tb = toolbarOf(QStringLiteral("c1"));
    REQUIRE(tb != nullptr);
    auto *label = tb->findChild<QLabel *>(QStringLiteral("qwtSubplotTitleLabel"));
    auto *rename = tb->findChild<QLineEdit *>(QStringLiteral("qwtSubplotRenameEdit"));
    REQUIRE(label != nullptr);
    REQUIRE(rename != nullptr);
    QMouseEvent dbl(QEvent::MouseButtonDblClick, QPointF(5, 5), QPointF(5, 5), QPointF(5, 5), Qt::LeftButton,
                    Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(label, &dbl);
    rename->setText(QStringLiteral("姿态角重命名"));
    QKeyEvent ret(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
    QApplication::sendEvent(rename, &ret);
    CHECK(tb->title() == QStringLiteral("姿态角重命名"));

    // 拆分 c1 → 新增 c3，文档 subplot 从 2 变 3，布局状态保留。
    auto *splitH = tb->findChild<QPushButton *>(QStringLiteral("qwtSubplotSplitH"));
    REQUIRE(splitH != nullptr);
    splitH->click();
    QApplication::processEvents();
    REQUIRE(page() != nullptr);
    CHECK(page()->subplotCount() == 3);
    CHECK(page()->subplotById(QStringLiteral("c3")) != nullptr);

    // 关闭拆出的 c3 → 回到 2；落盘后标题修改与 dockState 均持久化。
    auto *splitToolbar = toolbarOf(QStringLiteral("c3"));
    REQUIRE(splitToolbar != nullptr);
    auto *close = splitToolbar->findChild<QPushButton *>(QStringLiteral("qwtSubplotClose"));
    REQUIRE(close != nullptr);
    close->click();
    QApplication::processEvents();
    REQUIRE(page() != nullptr);
    CHECK(page()->subplotCount() == 2);
    REQUIRE(widget.save());
    QFile saved(path);
    REQUIRE(saved.open(QIODevice::ReadOnly));
    const QJsonObject written = QJsonDocument::fromJson(saved.readAll()).object();
    saved.close();
    const QJsonObject savedPage = written.value(QStringLiteral("pages")).toArray().first().toObject();
    CHECK(
        !savedPage.value(QStringLiteral("layout")).toObject().value(QStringLiteral("dockState")).toString().isEmpty());
    bool renamedSaved = false;
    for (const QJsonValue &child :
         savedPage.value(QStringLiteral("root")).toObject().value(QStringLiteral("children")).toArray())
    {
        const QJsonObject subplot = child.toObject().value(QStringLiteral("subplot")).toObject();
        if (subplot.value(QStringLiteral("id")).toString() == QStringLiteral("c1"))
            renamedSaved = subplot.value(QStringLiteral("title")).toString() == QStringLiteral("姿态角重命名");
    }
    CHECK(renamedSaved);
    widget.hide();
}

TEST_CASE("test plot editor qwt context split aligns with PJ4")
{
    static char _arg0[] = "test";
    static char *_argv[] = {_arg0};
    int _argc = 1;
    QApplication app(_argc, _argv);

    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("split.psplot"));

    PlotEditorWidget widget(nullptr, refFor(path));
    widget.setDataProvider(demoProvider());
    widget.resize(1000, 640);
    widget.show();
    QApplication::processEvents();
    widget.loadDocument(twoSubplotDocument(7));
    auto *page = widget.currentQwtPage();
    REQUIRE(page != nullptr);
    REQUIRE(page->subplotCount() == 2);

    std::vector<base::IAction> captured;
    widget.setContextMenuHandler(
        [&captured](const QPoint &, std::vector<base::IAction> actions) { captured = std::move(actions); });

    // 右键落在第一个 subplot 内部：拆分命令必须作用于这个 subplot 并真拆出新的 ADS dock。
    QwtSubplotWidget *first = page->subplots().first();
    REQUIRE(first != nullptr);
    const QPoint local = first->rect().center();
    const QPoint glob = first->mapToGlobal(local);
    QContextMenuEvent ev(QContextMenuEvent::Mouse, widget.mapFromGlobal(glob), glob);
    QApplication::sendEvent(&widget, &ev);
    REQUIRE(!captured.empty());

    const int before = page->subplotCount();
    bool ran = false;
    for (const base::IAction &a : captured)
    {
        if (a.id == QStringLiteral("plot.splitHorizontal") && a.run)
        {
            a.run();
            ran = true;
            break;
        }
    }
    REQUIRE(ran);
    QApplication::processEvents();
    auto *after = widget.currentQwtPage();
    REQUIRE(after != nullptr);
    // 真拆出一个新 subplot（旧网格补位语义只加空位、subplot 数不变）。
    CHECK(after->subplotCount() == before + 1);
    CHECK(after->subplotCount() >= 3);

    // 上下拆分同理。
    const int countBeforeSecond = after->subplotCount();
    captured.clear();
    QwtSubplotWidget *target = after->subplots().first();
    REQUIRE(target != nullptr);
    const QPoint glob2 = target->mapToGlobal(target->rect().center());
    QContextMenuEvent ev2(QContextMenuEvent::Mouse, widget.mapFromGlobal(glob2), glob2);
    QApplication::sendEvent(&widget, &ev2);
    REQUIRE(!captured.empty());
    for (const base::IAction &a : captured)
    {
        if (a.id == QStringLiteral("plot.splitVertical") && a.run)
        {
            a.run();
            break;
        }
    }
    QApplication::processEvents();
    auto *after2 = widget.currentQwtPage();
    REQUIRE(after2 != nullptr);
    CHECK(after2->subplotCount() == countBeforeSecond + 1);
    widget.hide();
}
