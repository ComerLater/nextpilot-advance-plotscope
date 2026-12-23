// 绘图页 customEditor 契约：声明/注册/资源匹配/四语义/撤销/工作台运行。
#include "PlotEditorProvider.h"
#include "PlotEditorWidget.h"
#include "plotscope/workbench/contrib/plotting/common/chart/qwtplot/QwtSubplotPage.h"
#include "ChannelMime.h"
#include "DataEngineService.h"
#include "Dataset.h"
#include "DatasetTable.h"
#include "DatasetTextModelProvider.h"
#include "workbench/services/textmodelResolver/common/textModelResolverService.h"
#include "product.h"
#include "workbench.h"
#include "platform/actions/common/actions.h"
#include "platform/commands/common/commands.h"
#include "platform/theme/common/colorUtils.h"
#include "parts/editor/editorPart.h"
#include "parts/statusbar/statusbarPart.h"
#include "workbench/common/editor/editorInput.h"
#include "workbench/services/editor/browser/editorResolverService.h"
#include "workbench/services/editor/common/editorService.h"

#include <QApplication>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMimeData>
#include <QSet>
#include <QTemporaryDir>
#include <QThread>

#include <cstdio>
#include <cstdlib>

#include "doctest_compat.h"

namespace {

using namespace nextpilot::plotscope;
using namespace nextpilot::plotscope::workbench;
using namespace nextpilot::plotscope::plot;

constexpr const char *kOwner = "core.plot";
constexpr const char *kViewType = "workbench.editor.plot";

IResourceEditorInput refFor(const QString &path)
{
    IResourceEditorInput ref;
    ref.resource = path;
    ref.label = path;
    return ref;
}

IExtensionContributions plotDoc()
{
    IExtensionContributions doc;
    IWebviewEditor editor;
    editor.viewType = QString::fromLatin1(kViewType);
    editor.displayName = QStringLiteral("Plot");
    ContributedEditorSelector selector;
    selector.filenamePattern = QStringLiteral("*.psplot");
    editor.selector.append(selector);
    editor.priority = QStringLiteral("default");
    doc.customEditors.append(editor);
    return doc;
}

} // namespace

TEST_CASE("test plot editor")
{
    static char _arg0[] = "test";
    static char *_argv[] = {_arg0};
    int _argc = 1;
    QApplication app(_argc, _argv);
    EditorResolverService registry;
    PlotEditorProvider provider(nullptr);

    const auto doc = plotDoc();
    CHECK(registry.validate(doc, QString::fromLatin1(kOwner)));
    registry.declare(doc, QString::fromLatin1(kOwner));

    CHECK(!registry.validate(doc, QStringLiteral("evil.owner")));
    CHECK(registry.registerEditor(QString::fromLatin1(kViewType), &provider, QStringLiteral("evil.owner")) == nullptr);

    auto handle = registry.registerEditor(QString::fromLatin1(kViewType), &provider, QString::fromLatin1(kOwner));
    CHECK(handle != nullptr);
    CHECK(registry.providerFor(QString::fromLatin1(kViewType)) == &provider);
    CHECK(registry.editorOwner(QString::fromLatin1(kViewType)) == QString::fromLatin1(kOwner));

    CHECK(provider.canOpen(refFor(QStringLiteral("/tmp/a.psplot"))));
    // canOpen 不是选型依据（选型看 selector）：不做后缀过滤。
    CHECK(provider.canOpen(refFor(QStringLiteral("/tmp/a.json"))));
    CHECK(registry.resolveEditor(refFor(QStringLiteral("/tmp/a.psplot"))) == QString::fromLatin1(kViewType));
    CHECK(registry.resolveEditor(refFor(QStringLiteral("/tmp/a.txt"))).isEmpty());

    QTemporaryDir dir;
    CHECK(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("demo.psplot"));
    {
        PlotEditorWidget widget(nullptr, refFor(path));
        CHECK(!widget.dirty());
        CHECK(provider.readonly() == false);
        CHECK(widget.save());
        CHECK(QFile::exists(path));
        CHECK(widget.plotPageCount() == 1); // 空文档回落到默认单页
    }

    // untitled（新建未落盘）文档的保存语义：输入带 Untitled 能力位，就地保存被守卫拒绝，
    // 另存为才落到真实文件（对位基准 AbstractTextResourceEditorInput.doSave 的 untitled 分支）。
    {
        IResourceEditorInput untitled;
        untitled.resource = QStringLiteral("untitled:/1.psplot");
        untitled.mime = QStringLiteral("application/x-psplot");
        untitled.label = QStringLiteral("新绘图 1");
        auto input = provider.createInput(untitled);
        CHECK(input != nullptr);
        CHECK(hasCapability(input->capabilities(), EditorInputCapabilities::Untitled));
        CHECK(input->save() == false); // 视图未绑 + 假路径：写不出文件
        QWidget *view = provider.createView(input, untitled, nullptr);
        CHECK(view != nullptr);
        CHECK(input->isDirty() == false);
        CHECK(input->save() == false); // 视图已绑也不能往 untitled:/ 写
        const QString savedPath = dir.filePath(QStringLiteral("untitled-saved.psplot"));
        IResourceEditorInput target = untitled;
        target.resource = savedPath;
        target.label = QStringLiteral("untitled-saved.psplot");
        auto saved = input->saveAs(target);
        CHECK(saved != nullptr);
        CHECK(QFile::exists(savedPath));
        CHECK(saved->resource().resource == savedPath);
        CHECK(!hasCapability(saved->capabilities(), EditorInputCapabilities::Untitled));
        delete view;
    }

    // 同一资源跨编辑器组打开：createInput 一次、createView 两次，两视图共享同一文档模型。
    // 一边改（加页/切图型）另一边立刻同步，脏态是模型级（两视图一致），保存一次落盘。
    {
        const QString path = dir.filePath(QStringLiteral("shared.psplot"));
        IResourceEditorInput shared = refFor(path);
        auto input = provider.createInput(shared);
        CHECK(input != nullptr);
        auto *viewA = qobject_cast<PlotEditorWidget *>(provider.createView(input, shared, nullptr));
        auto *viewB = qobject_cast<PlotEditorWidget *>(provider.createView(input, shared, nullptr));
        REQUIRE(viewA != nullptr);
        REQUIRE(viewB != nullptr);
        CHECK(viewA != viewB);
        CHECK(viewA->documentModel() == viewB->documentModel());
        CHECK(viewA->plotPageCount() == 1);
        viewA->newPage(); // 页数 1 → 2，模型内容变更广播到 viewB
        CHECK(viewB->plotPageCount() == 2);
        CHECK(input->isDirty());
        CHECK(viewA->dirty());
        CHECK(viewB->dirty());
        // viewB 改当前页图表类型，写回同一份模型；viewA 保存即包含两处改动。
        viewB->setCurrentPlotPage(1);
        viewB->setChartType(QStringLiteral("gauge"));
        CHECK(input->save());
        CHECK(!input->isDirty());
        CHECK(!viewA->dirty() && !viewB->dirty());
        QFile saved(path);
        REQUIRE(saved.open(QIODevice::ReadOnly));
        const QJsonDocument parsed = QJsonDocument::fromJson(saved.readAll());
        REQUIRE(parsed.isObject());
        const QJsonArray pages = parsed.object().value(QStringLiteral("pages")).toArray();
        REQUIRE(pages.size() == 2);
        const QJsonObject root = pages.at(1).toObject().value(QStringLiteral("root")).toObject();
        CHECK(root.value(QStringLiteral("kind")).toString() == QStringLiteral("subplot"));
        CHECK(root.value(QStringLiteral("subplot")).toObject().value(QStringLiteral("chartType")).toString() ==
              QStringLiteral("gauge"));
        delete viewA;
        delete viewB;
    }

    // 数据注入（契约内）：subplot 声明 datasetOrigin+channels，provider 按 origin/table.column
    // 返回真实通道；不注入时回落 demo。证明数据绑定能力就位且不需老的 DatasetId/AppContext 门面。
    {
        const QString path = dir.filePath(QStringLiteral("bound.psplot"));
        const QByteArray json = R"({
            "version":1,"name":"绑定数据",
            "pages":[{"id":"p1","title":"真实通道",
              "root":{"kind":"subplot","subplot":{"id":"c1","chartType":"timeseries","title":"ch",
                "datasetOrigin":"file:///log.ulg","channels":["sensor.t","sensor.x"]}}}]
        })";
        {
            QFile f(path);
            CHECK(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            f.write(json);
        }
        PlotEditorWidget widget(nullptr, refFor(path));
        CHECK(widget.currentSampleCount() == 64); // 无 provider：demo 采样
        QStringList requested;
        widget.setDataProvider([&requested](const QString &origin, const QString &table, const QString &column) {
            requested.append(column);
            CHECK(origin == QStringLiteral("file:///log.ulg"));
            CHECK(table == QStringLiteral("sensor"));
            PlotEditorWidget::ChannelData data;
            data.time = {0, 1, 2, 3, 4};
            data.value = {0, 1, 0, -1, 0};
            return data;
        });
        // 触发重渲染以走注入路径。
        widget.setChartType(QStringLiteral("timeseries"));
        CHECK(requested.size() == 2); // 两条通道各取一次（多通道不再只画第一条）
        CHECK(requested.at(0) == QStringLiteral("t"));
        CHECK(requested.at(1) == QStringLiteral("x"));
        CHECK(widget.currentSampleCount() == 5); // 真实通道 5 点而非 demo 64 点
    }

    // 多通道：subplot 声明两条通道 = 两条曲线，不再只画第一条；
    // 且未落盘文档可由 loadDocument 注入（新建 untitled 绘图走这条路，无磁盘内容可读）。
    {
        QJsonObject subplot;
        subplot.insert(QStringLiteral("id"), QStringLiteral("c1"));
        subplot.insert(QStringLiteral("chartType"), QStringLiteral("timeseries"));
        subplot.insert(QStringLiteral("title"), QStringLiteral("两通道"));
        subplot.insert(QStringLiteral("datasetOrigin"), QStringLiteral("7"));
        QJsonArray channels;
        channels.append(QStringLiteral("imu.roll"));
        channels.append(QStringLiteral("imu.pitch"));
        subplot.insert(QStringLiteral("channels"), channels);
        QJsonObject root;
        root.insert(QStringLiteral("kind"), QStringLiteral("subplot"));
        root.insert(QStringLiteral("subplot"), subplot);
        QJsonObject page;
        page.insert(QStringLiteral("id"), QStringLiteral("p1"));
        page.insert(QStringLiteral("title"), QStringLiteral("页 1"));
        page.insert(QStringLiteral("root"), root);
        QJsonArray pages;
        pages.append(page);
        QJsonObject document;
        document.insert(QStringLiteral("version"), 1);
        document.insert(QStringLiteral("name"), QStringLiteral("数据绘图"));
        document.insert(QStringLiteral("pages"), pages);

        PlotEditorWidget widget(nullptr, refFor(QStringLiteral("untitled:测试注入.psplot")));
        QStringList requested;
        widget.setDataProvider([&requested](const QString &, const QString &table, const QString &column) {
            requested.append(QStringLiteral("%1.%2").arg(table, column));
            PlotEditorWidget::ChannelData data;
            data.time = {0, 1, 2};
            data.value = {0, 1, 0};
            return data;
        });
        widget.loadDocument(document);
        CHECK(requested.size() == 2); // 两条通道都取数，不是只取 first()
        CHECK(requested.at(0) == QStringLiteral("imu.roll"));
        CHECK(requested.at(1) == QStringLiteral("imu.pitch"));
        CHECK(widget.currentSampleCount() == 3); // 真实通道 3 点，不是 demo 64 点
    }

    // 旧 .psplot 存档兼容：kind:"canvas"/"canvas"/viewType/extraAxes 仍可打开，
    // 保存时统一迁到 subplot/chartType/extraSubplots。
    {
        const QString path = dir.filePath(QStringLiteral("legacy-canvas.psplot"));
        const QByteArray json = R"({
            "version":1,"name":"旧存档",
            "pages":[{"id":"p1","title":"旧页",
              "layout":{"extraAxes":1},
              "root":{"kind":"canvas","canvas":{"id":"c1","viewType":"gauge","title":"旧仪表"}}}]
        })";
        {
            QFile f(path);
            CHECK(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            f.write(json);
        }
        PlotEditorWidget widget(nullptr, refFor(path));
        auto *page = widget.currentQwtPage();
        REQUIRE(page != nullptr);
        CHECK(page->subplotCount() == 2); // c1 + 旧 extraAxes 补出的空 subplot
        CHECK(widget.subplotCount() == 2);
        CHECK(page->subplotChartType(QStringLiteral("c1")) == QStringLiteral("gauge"));
        CHECK(page->subplotChartType(QStringLiteral("extra_1")).isEmpty());
        CHECK(widget.save());
        QFile out(path);
        REQUIRE(out.open(QIODevice::ReadOnly));
        const QJsonObject saved = QJsonDocument::fromJson(out.readAll()).object();
        const QJsonObject pageJson = saved.value(QStringLiteral("pages")).toArray().at(0).toObject();
        const QJsonObject root = pageJson.value(QStringLiteral("root")).toObject();
        CHECK(root.value(QStringLiteral("kind")).toString() == QStringLiteral("subplot"));
        CHECK(root.contains(QStringLiteral("subplot")));
        CHECK(!root.contains(QStringLiteral("canvas")));
        const QJsonObject subplot = root.value(QStringLiteral("subplot")).toObject();
        CHECK(subplot.value(QStringLiteral("chartType")).toString() == QStringLiteral("gauge"));
        CHECK(!subplot.contains(QStringLiteral("viewType")));
        const QJsonObject layout = pageJson.value(QStringLiteral("layout")).toObject();
        CHECK(layout.value(QStringLiteral("extraSubplots")).toInt() == 1);
        CHECK(!layout.contains(QStringLiteral("extraAxes")));
    }

    // 文档内多 plot 页签：一个 .psplot 的多页 = 多个图页签，标题取各页 title。
    {
        const QString multi = dir.filePath(QStringLiteral("multi.psplot"));
        const QByteArray json = R"({
            "version": 1, "name": "多页绘图",
            "pages": [
                {"id":"p1","title":"姿态角","root":{"kind":"subplot","subplot":{"id":"c1","chartType":"timeseries","title":"Roll"}}},
                {"id":"p2","title":"角速度","root":{"kind":"subplot","subplot":{"id":"c2","chartType":"timeseries","title":"Gyro"}}},
                {"id":"p3","title":"控制输出","root":{"kind":"subplot","subplot":{"id":"c3","chartType":"timeseries","title":"PWM"}}}
            ]
        })";
        {
            QFile f(multi);
            CHECK(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            f.write(json);
        }
        PlotEditorWidget widget(nullptr, refFor(multi));
        CHECK(widget.plotPageCount() == 3);
        CHECK(widget.plotPageTitle(0) == QStringLiteral("姿态角"));
        CHECK(widget.plotPageTitle(1) == QStringLiteral("角速度"));
        CHECK(widget.plotPageTitle(2) == QStringLiteral("控制输出"));
        // 逐页 show + paint：任一页曲线数据悬空都会在这里段错误。
        widget.resize(1024, 640);
        widget.show();
        QApplication::processEvents();
        for (int i = 0; i < widget.plotPageCount(); ++i)
        {
            widget.setCurrentPlotPage(i);
            QApplication::processEvents();
        }

        // 交互层回来：A/B、书签、三态工具、视口缩放、布局拆分。
        widget.setCurrentPlotPage(0);
        CHECK(!widget.abEnabled());
        widget.toggleAB();
        CHECK(widget.abEnabled());
        widget.toggleAB();
        CHECK(!widget.abEnabled()); // 再按清除

        CHECK(widget.bookmarkCount() == 0);
        widget.addBookmark();
        CHECK(widget.bookmarkCount() == 1);

        widget.setTool(QStringLiteral("pan"));
        CHECK(widget.tool() == QStringLiteral("pan"));
        widget.setTool(QStringLiteral("zoomIn"));
        CHECK(widget.tool() == QStringLiteral("zoomIn"));
        widget.setTool(QStringLiteral("zoomOut"));
        CHECK(widget.tool() == QStringLiteral("zoomOut"));
        widget.setTool(QStringLiteral("pan"));

        // 显示组三个开关必须双向且状态可读回（ribbon 按钮勾选态按它回写）：
        // 开关命令只翻真实状态，不写死 true，否则第二次点击就"按了没反应"。
        CHECK(widget.gridVisible());
        widget.setGridVisible(!widget.gridVisible());
        CHECK(!widget.gridVisible());
        widget.setGridVisible(!widget.gridVisible());
        CHECK(widget.gridVisible());
        CHECK(widget.boxVisible());
        widget.setBoxVisible(!widget.boxVisible());
        CHECK(!widget.boxVisible());
        widget.setBoxVisible(!widget.boxVisible());
        CHECK(widget.boxVisible());
        // 图例默认关（Legend::m_visible=false，无名曲线不该进图例），与 grid/box 默认开不同。
        // 验证点是"状态可读回且能双向翻转"，不假设默认 true。
        const bool legendStart = widget.legendVisible();
        widget.setLegendVisible(!legendStart);
        CHECK(widget.legendVisible() == !legendStart);
        widget.setLegendVisible(legendStart);
        CHECK(widget.legendVisible() == legendStart);
        // 图例不能只翻状态：无名曲线不进图例，会出现"按钮勾上、画布空白"。
        // 这里按像素判：开/关两种状态抓出来的画面必须不同。
        {
            widget.setLegendVisible(false);
            widget.repaint();
            QApplication::processEvents();
            const QImage legendOff = widget.grab().toImage();
            widget.setLegendVisible(true);
            widget.repaint();
            QApplication::processEvents();
            const QImage legendOn = widget.grab().toImage();
            CHECK(legendOn != legendOff);
            widget.setLegendVisible(legendStart);
        }

        // 视图撤销：任何视口变更都留一步历史；没有历史时"撤销视图"按钮应判成禁用。
        CHECK(!widget.canUndoView());
        widget.zoomIn();
        CHECK(widget.canUndoView());
        CHECK(widget.undoViewState());
        CHECK(!widget.canUndoView()); // 历史只有一步，回退后即空
        widget.zoomOut();
        widget.resetView();
        // 可执行态的前置状态（删除子图）：命令层按 subplotCount 判定 enabled。
        const int subplotsBefore = widget.subplotCount();
        widget.splitHorizontal();
        CHECK(widget.subplotCount() >= subplotsBefore);
        widget.splitVertical();
        CHECK(widget.subplotCount() >= subplotsBefore);
        CHECK(widget.subplotCount() > 1);

        // 12 种图表类型真实渲染：逐型切换，fastplot 退役后全部由 Qwt 画布承载，
        // 特殊图表走 QwtChartItem 自绘并收起坐标轴，坐标系类保持 Qwt 轴/网格。
        const QString kAllTypes[] = {
            QStringLiteral("timeseries"), QStringLiteral("xy"),      QStringLiteral("scatter"),
            QStringLiteral("traj3d"),     QStringLiteral("map"),     QStringLiteral("bar"),
            QStringLiteral("histogram"),  QStringLiteral("fft"),     QStringLiteral("surface3d"),
            QStringLiteral("horizon"),    QStringLiteral("compass"), QStringLiteral("gauge"),
        };
        widget.setCurrentPlotPage(0);
        for (const QString &kind : kAllTypes)
        {
            widget.setChartType(kind);
            // 强制 paint：QwtChartItem 绘制路径必须真正走一遍才能抓到空数据/悬空引用回归。
            if (auto *page = widget.currentQwtPage())
            {
                page->show();
                page->repaint();
            }
            QApplication::processEvents();
            auto *page = widget.currentQwtPage();
            CHECK(page != nullptr);
            if (!page)
                continue;
            const bool special =
                (kind == QStringLiteral("traj3d") || kind == QStringLiteral("map") || kind == QStringLiteral("bar") ||
                 kind == QStringLiteral("histogram") || kind == QStringLiteral("fft") ||
                 kind == QStringLiteral("surface3d") || kind == QStringLiteral("horizon") ||
                 kind == QStringLiteral("compass") || kind == QStringLiteral("gauge"));
            const QString subId = page->activeSubplotId();
            CHECK(page->subplotChartType(subId) == (special ? kind : QString()));
            CHECK(page->grab().isNull() == false);
        }
        // 撤销栈仍覆盖图型切换（当前页仍存在）。
        const int pagesBeforeUndo = widget.plotPageCount();
        widget.setChartType(QStringLiteral("gauge"));
        CHECK(widget.currentQwtPage() != nullptr);
        CHECK(widget.canUndoDocument());
        CHECK(widget.undoDocument());
        CHECK(widget.plotPageCount() == pagesBeforeUndo);

        QApplication::processEvents();
        widget.hide();
    }

    // 拖放接收端（PJ4 第一手势）：channel_mime / series_mime 落到文档 JSON 层。
    // 落空白新建 subplot、落已有图叠加、异源新建，均经现有 renderDocument 与 DataProvider。
    {
        PlotEditorWidget widget(nullptr, refFor(QStringLiteral("untitled:拖放.psplot")));
        widget.resize(800, 600);
        widget.show();
        QApplication::processEvents();
        QStringList requested;
        widget.setDataProvider([&requested](const QString &, const QString &table, const QString &column) {
            requested.append(QStringLiteral("%1.%2").arg(table, column));
            PlotEditorWidget::ChannelData data;
            data.time = {0, 1, 2};
            data.value = {0, 1, 0};
            return data;
        });

        // 落空白（角点，未命中任何 Axes）：新建第一条曲线 subplot。
        QMimeData m1;
        m1.setData(QString::fromLatin1(dataengine::channel_mime::type()),
                   dataengine::channel_mime::encode(7, QStringLiteral("imu"), QStringLiteral("roll")).toUtf8());
        QDragEnterEvent enter(QPoint(2, 2), Qt::CopyAction, &m1, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(&widget, &enter);
        CHECK(enter.isAccepted());
        QDropEvent drop(QPoint(2, 2), Qt::CopyAction, &m1, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(&widget, &drop);
        CHECK(drop.isAccepted());
        CHECK(requested.contains(QStringLiteral("imu.roll")));
        CHECK(widget.dirty());
        CHECK(widget.canUndoDocument());

        // 同源通道落到已有 subplot（中心命中第 0 个 subplot）：叠加，不新增 subplot。
        const int subplotsBefore = widget.subplotCount();
        QMimeData m2;
        m2.setData(QString::fromLatin1(dataengine::channel_mime::type()),
                   dataengine::channel_mime::encode(7, QStringLiteral("imu"), QStringLiteral("pitch")).toUtf8());
        // 落到左侧 subplot 中心（页坐标约 (190,260)，在第一个 subplot 的 0..387 内）
        QDragEnterEvent enter2(QPoint(200, 300), Qt::CopyAction, &m2, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(&widget, &enter2);
        QDropEvent drop2(QPoint(200, 300), Qt::CopyAction, &m2, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(&widget, &drop2);
        CHECK(drop2.isAccepted());
        CHECK(requested.contains(QStringLiteral("imu.pitch")));
        CHECK(widget.subplotCount() == subplotsBefore);

        // 异源通道（dataset 8）落到已绑 dataset 7 的 subplot：新建 subplot，而非串源。
        QMimeData m3;
        m3.setData(QString::fromLatin1(dataengine::channel_mime::type()),
                   dataengine::channel_mime::encode(8, QStringLiteral("gps"), QStringLiteral("lat")).toUtf8());
        QDragEnterEvent enter3(QPoint(200, 300), Qt::CopyAction, &m3, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(&widget, &enter3);
        QDropEvent drop3(QPoint(200, 300), Qt::CopyAction, &m3, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(&widget, &drop3);
        CHECK(drop3.isAccepted());
        CHECK(requested.contains(QStringLiteral("gps.lat")));
        CHECK(widget.subplotCount() == subplotsBefore + 1);

        // series_mime 亦可识别（曲线从另一画布移动过来）。
        QMimeData m4;
        m4.setData(QString::fromLatin1(dataengine::series_mime::type()),
                   dataengine::series_mime::encode(0, QStringLiteral("k"), 7, QStringLiteral("imu"),
                                                   QStringLiteral("yaw"), QStringLiteral("imu.yaw"))
                       .toUtf8());
        QDragEnterEvent enter4(QPoint(2, 2), Qt::CopyAction, &m4, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(&widget, &enter4);
        CHECK(enter4.isAccepted());

        // 非本仓 MIME 不接收。
        QMimeData unrelated;
        unrelated.setText(QStringLiteral("hello"));
        QDragEnterEvent enterBad(QPoint(2, 2), Qt::CopyAction, &unrelated, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(&widget, &enterBad);
        CHECK(!enterBad.isAccepted());

        widget.hide();
    }

    handle->dispose();
    CHECK(registry.providerFor(QString::fromLatin1(kViewType)) == nullptr);
    CHECK(registry.resolveEditor(refFor(QStringLiteral("/tmp/a.psplot"))).isEmpty());

    registry.undeclare(QString::fromLatin1(kOwner));

    {
        product::IProductConfiguration spec;
        spec.id = QStringLiteral("plot-editor-e2e");
        spec.displayName = QStringLiteral("Plot Editor E2E");
        Workbench workbench(spec, QString(), QStringLiteral("/tmp/ps-plot-ext-root"));
        workbench.startup();

        // 绘图语义色：contribution 构造期直接 registerColor 注册 charts.* token（对位
        // VSCode 内置 contrib），不是扩展 contributes，也不撞 registerExtension 守卫。
        // 游标/A-B 两个 token 进了 ColorRegistry，且有深浅双值默认值；网格色走官方
        // charts.lines，不自创 charts.grid（避免与 charts.foreground 曲线撞色）。
        auto &colorReg = theme::getColorRegistry();
        const auto chartTokens = colorReg.getColors();
        for (const char *id : {"charts.cursor", "charts.abMeasure"})
        {
            bool found = false;
            for (const theme::ColorContribution &c : chartTokens)
                if (c.id == QString::fromLatin1(id))
                    found = true;
            CHECK(found);
        }
        // 兜底色非空且不是洋红哨兵：主题取色能拿到真实颜色（历史硬编码 #f2b134 一族）。
        {
            // 唯一声明在 platform/theme/common/themeService.h（对位 themeService.ts:43）。
            struct ThemeStub : workbench::IColorTheme
            {
                theme::ColorScheme type() const override { return theme::ColorScheme::DARK; }
                QString label() const override { return QStringLiteral("stub"); }
                std::optional<QColor> getColor(const theme::ColorIdentifier &, bool) const override
                {
                    return std::nullopt;
                }
                bool defines(const theme::ColorIdentifier &) const override { return false; }
                std::optional<ITokenStyle> getTokenStyleMetadata(const QString &, const QStringList &,
                                                                 const QString &) const override
                {
                    return std::nullopt;
                }
            } stub;
            const auto cursor = colorReg.resolveDefaultColor(QStringLiteral("charts.cursor"), stub);
            CHECK(cursor.has_value());
            CHECK(*cursor != QColor(QStringLiteral("#FF00FF")));
        }

        auto *resolver = workbench.editorResolver();
        CHECK(resolver != nullptr);
        CHECK(resolver->providerFor(QString::fromLatin1(kViewType)) != nullptr);
        CHECK(resolver->editorOwner(QString::fromLatin1(kViewType)) == QString::fromLatin1(kOwner));
        CHECK(resolver->resolveEditor(refFor(QStringLiteral("/tmp/frame.psplot"))) == QString::fromLatin1(kViewType));
        // 非本编辑器后缀不抢：.txt 落到内置文本编辑器（builtin, scheme=file），不是绘图页。
        CHECK(resolver->resolveEditor(refFor(QStringLiteral("/tmp/notes.txt"))) != QString::fromLatin1(kViewType));

        // Ribbon「绘图」页按 VSCode contributes 契约就位：页/组在 MenuRegistry，
        // 按钮在 menubar/<page>，命令注册在 CommandsRegistry。
        auto &menus = menuRegistry();
        const QString plotMenu = MenuId::menubar(QStringLiteral("ribbon.page.plot"));
        const auto plotItems = menus.getMenuItems(plotMenu);
        CHECK(!plotItems.isEmpty());
        bool hasNewPage = false, hasChartType = false;
        bool hasAB = false, hasBookmark = false, hasPan = false, hasPickGrid = false;
        for (const RibbonMenuItem &item : plotItems)
        {
            if (item.command == QStringLiteral("plot.page.new"))
                hasNewPage = true;
            if (item.command.startsWith(QStringLiteral("plot.type.")))
                hasChartType = true;
            if (item.command == QStringLiteral("plot.ab.toggle"))
                hasAB = true;
            if (item.command == QStringLiteral("plot.bookmark.add"))
                hasBookmark = true;
            if (item.command == QStringLiteral("plot.tool.pan"))
                hasPan = true;
            if (item.command == QStringLiteral("plot.layout.pickGrid"))
                hasPickGrid = true;
        }
        CHECK(hasNewPage);
        CHECK(hasChartType);
        CHECK(hasAB);
        CHECK(hasBookmark);
        CHECK(hasPan);
        CHECK(hasPickGrid);
        // 导出/截图挂在文件页、播放挂数据页（pageOfGroup 按 group 前缀分流），
        // 不是绘图页的按钮；到各自归属页验证，避免用错的页查导致假失败。
        bool hasExportPng = false, hasScreenshot = false, hasPlay = false;
        for (const RibbonMenuItem &item : menus.getMenuItems(MenuId::menubar(QStringLiteral("ribbon.page.file"))))
        {
            if (item.command == QStringLiteral("plot.export.png"))
                hasExportPng = true;
            if (item.command == QStringLiteral("plot.screenshot"))
                hasScreenshot = true;
        }
        for (const RibbonMenuItem &item : menus.getMenuItems(MenuId::menubar(QStringLiteral("ribbon.page.data"))))
        {
            if (item.command == QStringLiteral("plot.play.toggle"))
                hasPlay = true;
        }
        CHECK(hasExportPng);
        CHECK(hasScreenshot);
        CHECK(hasPlay);
        const auto groups = menus.menuGroupsOf(QStringLiteral("ribbon.page.plot"));
        CHECK(groups.size() >= 6); // 页面/布局/显示/交互/图表类型/曲线与轴（导出/播放不在绘图页）

        // 命令面板可达性（对位基准 registerAction2 的 f1=true）：命令面板候选只从
        // MenuId::commandPalette() 取，绘图命令若只挂 menubar 就会在 Ctrl+Shift+P 里消失。
        QSet<QString> paletteIds;
        for (const RibbonMenuItem &item : menus.getMenuItems(MenuId::commandPalette()))
            paletteIds.insert(item.command);
        QStringList plotOwnedIds;
        for (const QString &menuId :
             {plotMenu, MenuId::menubar(QStringLiteral("ribbon.page.file")),
              MenuId::menubar(QStringLiteral("ribbon.page.home")), MenuId::menubar(QStringLiteral("ribbon.page.data"))})
        {
            for (const RibbonMenuItem &item : menus.getMenuItems(menuId))
            {
                if (item.owner != QString::fromLatin1(kOwner))
                    continue;
                if (!plotOwnedIds.contains(item.command))
                    plotOwnedIds.append(item.command);
            }
        }
        CHECK(plotOwnedIds.size() >= 20); // 绘图页/文件页/开始页/数据页上的全部绘图命令
        for (const QString &id : plotOwnedIds)
            CHECK(paletteIds.contains(id));

        const IResourceEditorInput plotRef = refFor(QStringLiteral("/tmp/frame.psplot"));
        QWidget *opened = workbench.editorService()->openEditor(QString::fromLatin1(kViewType), plotRef);
        CHECK(opened != nullptr);
        auto *plotWidget = dynamic_cast<PlotEditorWidget *>(opened);
        CHECK(plotWidget != nullptr);

        // openedEditors() 读回当前页签（对位基准 getEditors），是
        // saveState 写 workspace 存储 editorpart.state 的数据源。刚开的绘图页须在列。
        {
            const auto openedList = workbench.editorService()->openedEditors();
            CHECK(openedList.size() >= 1);
            bool hasPlot = false;
            for (const auto &entry : openedList)
                if (entry.viewType == QLatin1String(kViewType) && entry.ref == plotRef)
                    hasPlot = true;
            CHECK(hasPlot);
        }

        // Ribbon 命令执行：handler 经 provider 的 activeEditor 作用到当前绘图页。
        // 首个 editor 默认激活；执行「新建页」应让页数 +1。
        const int pagesBefore = plotWidget->plotPageCount();
        QString cmdError;
        const QVariant cmdResult = nextpilot::plotscope::commands::commandsRegistry().executeById(
            QStringLiteral("plot.page.new"), QVariantMap(), &cmdError);
        CHECK(cmdError.isEmpty());
        CHECK(cmdResult.isValid());
        CHECK(plotWidget->plotPageCount() == pagesBefore + 1);

        // 交互命令也走同一条 VSCode 命令注册链：handler 作用到当前激活页。
        auto execPlot = [&](const QString &id) {
            QString err;
            const QVariant r = commands::commandsRegistry().executeById(id, QVariantMap(), &err);
            CHECK(err.isEmpty());
            CHECK(r.isValid());
        };
        CHECK(!plotWidget->abEnabled());
        execPlot(QStringLiteral("plot.ab.toggle"));
        CHECK(plotWidget->abEnabled());
        execPlot(QStringLiteral("plot.ab.toggle"));
        CHECK(!plotWidget->abEnabled());
        // 状态栏 flash 在命令 handler 里发出，命令面板（无参 executeById）与 Ribbon 按钮
        // 两条路径共用同一反馈。这里走 execPlot（命令面板等价路径），捕获 statusFlashed
        // 断言反馈到达状态栏。
        QStringList flashed;
        QObject::connect(&workbench.statusbarService(),
                         &nextpilot::plotscope::statusbar::StatusbarService::statusFlashed,
                         [&](const QString &text) { flashed.append(text); });
        const int marksBefore = plotWidget->bookmarkCount();
        execPlot(QStringLiteral("plot.bookmark.add"));
        CHECK(plotWidget->bookmarkCount() == marksBefore + 1);
        CHECK(flashed.contains(QStringLiteral("已在当前游标位置添加标记")));
        execPlot(QStringLiteral("plot.tool.pan"));
        CHECK(plotWidget->tool() == QStringLiteral("pan"));
        execPlot(QStringLiteral("plot.tool.zoomInMode"));
        CHECK(plotWidget->tool() == QStringLiteral("zoomIn"));
        execPlot(QStringLiteral("plot.tool.pan"));

        // ribbon「绘图」页其余按钮逐个走注册表：命令在、handler 空转是"点了没反应"的
        // 另一条来源，这里按真实状态回读判定（显示三开关各翻两次必须回到原态）。
        for (const QString &id : {QStringLiteral("plot.display.grid"), QStringLiteral("plot.display.box"),
                                  QStringLiteral("plot.display.legend")})
        {
            const bool beforeGrid = plotWidget->gridVisible();
            const bool beforeBox = plotWidget->boxVisible();
            const bool beforeLegend = plotWidget->legendVisible();
            execPlot(id);
            execPlot(id);
            CHECK(plotWidget->gridVisible() == beforeGrid);
            CHECK(plotWidget->boxVisible() == beforeBox);
            CHECK(plotWidget->legendVisible() == beforeLegend);
        }
        execPlot(QStringLiteral("plot.display.autoscale"));
        execPlot(QStringLiteral("plot.tool.zoomOutMode"));
        CHECK(plotWidget->tool() == QStringLiteral("zoomOut"));

        // 视图历史：放大/恢复都要留下"改之前"的范围，撤销视图才有东西可退。
        // 以前是在改范围**之前**记一步（基线等于当前 → 不入栈），撤销视图永远空转。
        CHECK(!plotWidget->canUndoView());
        execPlot(QStringLiteral("plot.tool.zoomInMode"));
        plotWidget->zoomIn();
        CHECK(plotWidget->canUndoView());
        execPlot(QStringLiteral("plot.view.undo"));
        CHECK(!plotWidget->canUndoView());
        execPlot(QStringLiteral("plot.tool.reset"));
        // reset 也是一次视图变化：resetView() 会 recordViewState，让"恢复"可被撤销回退。
        CHECK(plotWidget->canUndoView());
        execPlot(QStringLiteral("plot.view.undo")); // 撤销恢复，回到没有历史的初态
        CHECK(!plotWidget->canUndoView());

        // 播放组：范围要按样本 X 首末接线，播放头才会出现在画布上。
        // 以前 setPlaybackRange 与 Axes::setPlayhead 都没有调用者 → 四个按钮全是死键。
        CHECK(plotWidget->hasPlaybackRange());
        CHECK(!plotWidget->isPlaying());
        execPlot(QStringLiteral("plot.play.toggle"));
        CHECK(plotWidget->isPlaying());
        execPlot(QStringLiteral("plot.play.toggle"));
        CHECK(!plotWidget->isPlaying());
        execPlot(QStringLiteral("plot.play.replay"));
        CHECK(plotWidget->playheadActive());
        CHECK(qAbs(plotWidget->playheadTime()) < 1e-9);
        execPlot(QStringLiteral("plot.play.step"));
        CHECK(plotWidget->playheadTime() > 0.0);
        const int pagesBeforeClose = plotWidget->plotPageCount();
        CHECK(pagesBeforeClose > 1);                 // 前面已执行过 plot.page.new，当前不止一页
        execPlot(QStringLiteral("plot.page.close")); // 多页时删当前页，页数 -1
        CHECK(plotWidget->plotPageCount() == pagesBeforeClose - 1);
        // 只剩一页时门禁生效：再删不动，页数保持不变。
        while (plotWidget->plotPageCount() > 1)
            execPlot(QStringLiteral("plot.page.close"));
        const int lastPageCount = plotWidget->plotPageCount();
        execPlot(QStringLiteral("plot.page.close"));
        CHECK(plotWidget->plotPageCount() == lastPageCount);
        for (const QString &kind : {QStringLiteral("xy"), QStringLiteral("scatter")})
            execPlot(QStringLiteral("plot.type.") + kind);

        // 布局组增删：改的是文档（page.layout.extraSubplots），
        // 加一格必须多一个坐标系并标脏，减一格必须回到原数。
        const int subplotsBefore = plotWidget->subplotCount();
        execPlot(QStringLiteral("plot.layout.add"));
        CHECK(plotWidget->subplotCount() == subplotsBefore + 1);
        CHECK(plotWidget->dirty());
        execPlot(QStringLiteral("plot.layout.remove"));
        CHECK(plotWidget->subplotCount() == subplotsBefore);

        // 播放组：会话级时间游标 API + Ribbon 命令端到端。
        CHECK(plotWidget->playbackEngine() != nullptr);
        plotWidget->setPlaybackRange(0.0, 10.0);
        plotWidget->setCurrentTime(3.0);
        plotWidget->stepForward();
        execPlot(QStringLiteral("plot.play.toggle"));
        CHECK(plotWidget->isPlaying());
        execPlot(QStringLiteral("plot.play.toggle"));
        CHECK(!plotWidget->isPlaying());
        execPlot(QStringLiteral("plot.play.replay"));
        execPlot(QStringLiteral("plot.play.step"));
        execPlot(QStringLiteral("plot.play.loop"));
        CHECK(plotWidget->isLooping());

        // 强制走绘制路径：ArrayData 若只挂在栈上，曲线持悬空指针，
        // 这里 show + processEvents 触发 Axes::paintEvent 会直接段错误。
        // 用 QTest 风格的事件冲洗，不依赖真实显示服务器。
        opened->resize(1024, 640);
        opened->show();
        QApplication::processEvents();
        opened->update();
        QApplication::processEvents();
        opened->hide();

        // 编辑区多文件页签：不同 .psplot 资源各占一个 tab；
        // 同一资源重复打开只置前、不新增（对位 VSCode editor group）。
        QWidget *a = workbench.editorService()->openEditor(QString::fromLatin1(kViewType),
                                                           refFor(QStringLiteral("/tmp/plot-a.psplot")));
        QWidget *b = workbench.editorService()->openEditor(QString::fromLatin1(kViewType),
                                                           refFor(QStringLiteral("/tmp/plot-b.psplot")));
        QWidget *c = workbench.editorService()->openEditor(QString::fromLatin1(kViewType),
                                                           refFor(QStringLiteral("/tmp/plot-c.psplot")));
        CHECK(a != nullptr && b != nullptr && c != nullptr);
        CHECK(a != b && b != c && a != c);
        EditorPart *part = workbench.editorPart();
        CHECK(part != nullptr);
        const int before = part->widgets().size();
        CHECK(before >= 3); // frame + a + b + c
        QWidget *again = workbench.editorService()->openEditor(QString::fromLatin1(kViewType),
                                                               refFor(QStringLiteral("/tmp/plot-b.psplot")));
        CHECK(again == b);
        CHECK(part->widgets().size() == before); // 重复打开不新增页签
    }

    // Workbench 析构触发 contribution.dispose() → deregisterColor 按 id 精确撤销。
    // 撤销后 ColorRegistry 不再有 charts.* token（不留悬挂默认值）。
    {
        const auto colorsAfterDispose = theme::getColorRegistry().getColors();
        for (const theme::ColorContribution &c : colorsAfterDispose)
        {
            CHECK(c.id != QStringLiteral("charts.cursor"));
            CHECK(c.id != QStringLiteral("charts.abMeasure"));
        }
    }

    // dataset → ITextModelService → 绘图页的真实通道绑定（不再只靠注入假 provider）。
    {
        using namespace nextpilot::plotscope;
        auto *datasetModels = new dataengine::ModelService();
        auto *datasetService = new dataengine::DataEngineService(*datasetModels);
        auto ds = dataengine::Dataset::create(QStringLiteral("flight"), QStringLiteral("csv"));
        ds.addTable(QStringLiteral("imu"), QVector<double>{0.0, 1.0, 2.0});
        ds.addF64Column(QStringLiteral("imu"), QStringLiteral("x"), QStringLiteral("m"),
                        QVector<double>{1.0, 2.0, 3.0});
        const auto id = datasetModels->createModel(std::move(ds));

        dataengine::DatasetTextModelContentProvider textProvider(datasetModels);
        editor::TextModelResolverService modelService(nullptr, nullptr);
        for (const QString &scheme :
             {QStringLiteral("dataset"), QStringLiteral("file"), QStringLiteral("stream"), QStringLiteral("serial")})
            modelService.registerTextModelContentProvider(scheme, &textProvider);
        PlotEditorProvider boundProvider(nullptr);
        boundProvider.setTextModelService(&modelService);

        const QString path = dir.filePath(QStringLiteral("bound-by-model.psplot"));
        const QByteArray json = R"({
            "version":1,"name":"ITextModel 通道",
            "pages":[{"id":"p1","title":"真实通道",
              "root":{"kind":"subplot","subplot":{"id":"c1","chartType":"timeseries","title":"ch",
                "datasetOrigin":"flight","channels":["imu.x"]}}}]
        })";
        {
            QFile f(path);
            CHECK(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            f.write(json);
        }
        QWidget *widget = boundProvider.createEditor(refFor(path), nullptr);
        auto *editor = qobject_cast<PlotEditorWidget *>(widget);
        CHECK(editor != nullptr);
        // 构造函数先 renderDocument（此时 provider 还没挂上），显式触发一次重渲染。
        editor->setChartType(QStringLiteral("timeseries"));
        CHECK(editor->currentSampleCount() == 3);
        delete widget;

        (void)id;
        delete datasetService;
        delete datasetModels;
    }

    //  数据集 → 绘图：数据侧把 origin+channels 交给绘图侧后，绘图侧经
    // setInitialDocument 装载未落盘文档（untitled:），多通道各成一条曲线。
    {
        using namespace nextpilot::plotscope;
        auto *datasetModels = new dataengine::ModelService();
        auto *datasetService = new dataengine::DataEngineService(*datasetModels);
        auto ds = dataengine::Dataset::create(QStringLiteral("flight"), QStringLiteral("csv"));
        ds.addTable(QStringLiteral("imu"), QVector<double>{0.0, 1.0, 2.0});
        ds.addF64Column(QStringLiteral("imu"), QStringLiteral("x"), QStringLiteral("m"),
                        QVector<double>{1.0, 2.0, 3.0});
        ds.addF64Column(QStringLiteral("imu"), QStringLiteral("y"), QStringLiteral("m"),
                        QVector<double>{3.0, 2.0, 1.0});
        datasetModels->createModel(std::move(ds));

        dataengine::DatasetTextModelContentProvider textProvider(datasetModels);
        editor::TextModelResolverService modelService(nullptr, nullptr);
        for (const QString &scheme :
             {QStringLiteral("dataset"), QStringLiteral("file"), QStringLiteral("stream"), QStringLiteral("serial")})
            modelService.registerTextModelContentProvider(scheme, &textProvider);

        PlotEditorProvider provider(nullptr);
        provider.setTextModelService(&modelService);

        // 与 PlotCommands 的 plot.document.fromData 生成的结构一致。
        QJsonObject doc;
        doc.insert(QStringLiteral("version"), 1);
        doc.insert(QStringLiteral("name"), QStringLiteral("flight"));
        QJsonObject subplot;
        subplot.insert(QStringLiteral("id"), QStringLiteral("c1"));
        subplot.insert(QStringLiteral("chartType"), QStringLiteral("timeseries"));
        subplot.insert(QStringLiteral("title"), QStringLiteral("flight"));
        subplot.insert(QStringLiteral("datasetOrigin"), QStringLiteral("flight"));
        subplot.insert(QStringLiteral("channels"), QJsonArray{QStringLiteral("imu.x"), QStringLiteral("imu.y")});
        QJsonObject root;
        root.insert(QStringLiteral("kind"), QStringLiteral("subplot"));
        root.insert(QStringLiteral("subplot"), subplot);
        QJsonObject page;
        page.insert(QStringLiteral("id"), QStringLiteral("p1"));
        page.insert(QStringLiteral("title"), QStringLiteral("页 1"));
        page.insert(QStringLiteral("root"), root);
        doc.insert(QStringLiteral("pages"), QJsonArray{page});

        const QString resource = QStringLiteral("untitled:新绘图 99.psplot");
        provider.setInitialDocument(resource, doc);
        auto *editor = qobject_cast<PlotEditorWidget *>(provider.createEditor(refFor(resource), nullptr));
        CHECK(editor != nullptr);
        CHECK(editor->currentSampleCount() == 3); // 真实数据集 3 点，不是 demo 64 点
        // 初始文档取用一次即清：同一资源再开不会拿到旧内容。
        auto *again = qobject_cast<PlotEditorWidget *>(provider.createEditor(refFor(resource), nullptr));
        CHECK(again->currentSampleCount() == 64);
        delete again;
        delete editor;
        delete datasetService;
        delete datasetModels;
    }

    // file:/ 外部资源晚到：借条先挂起（回落 demo），ulg 摄取完成后自动重渲染成真实通道。
    {
        using namespace nextpilot::plotscope;
        auto *lateModels = new dataengine::ModelService();
        auto *lateService = new dataengine::DataEngineService(*lateModels);

        dataengine::DatasetTextModelContentProvider textProvider(lateModels);
        editor::TextModelResolverService modelService(nullptr, nullptr);
        for (const QString &scheme :
             {QStringLiteral("dataset"), QStringLiteral("file"), QStringLiteral("stream"), QStringLiteral("serial")})
            modelService.registerTextModelContentProvider(scheme, &textProvider);
        PlotEditorProvider provider(nullptr);
        provider.setTextModelService(&modelService);

        const QString path = dir.filePath(QStringLiteral("late-ulg.psplot"));
        const QByteArray json = R"({
            "version":1,"name":"晚到 ulg",
            "pages":[{"id":"p1","title":"真实通道",
              "root":{"kind":"subplot","subplot":{"id":"c1","chartType":"timeseries","title":"ch",
                "datasetOrigin":"file:/tmp/flight.ulg","channels":["imu.x"]}}}]
        })";
        {
            QFile f(path);
            CHECK(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            f.write(json);
        }
        QWidget *widget = provider.createEditor(refFor(path), nullptr);
        auto *editor = qobject_cast<PlotEditorWidget *>(widget);
        CHECK(editor != nullptr);
        editor->setChartType(QStringLiteral("timeseries")); // 触发首次取数：借条挂起、回落 demo
        CHECK(editor->currentSampleCount() == 64);

        auto late = dataengine::Dataset::create(QStringLiteral("flight"), QStringLiteral("csv"));
        late.addTable(QStringLiteral("imu"), QVector<double>{0.0, 1.0, 2.0});
        late.addF64Column(QStringLiteral("imu"), QStringLiteral("x"), QStringLiteral("m"),
                          QVector<double>{1.0, 2.0, 3.0});
        lateModels->createModel(std::move(late)); // datasetAdded → 借条 resolve → 重渲染
        for (int i = 0; i < 20 && editor->currentSampleCount() != 3; ++i)
        {
            QApplication::processEvents();
            QThread::msleep(10);
        }
        CHECK(editor->currentSampleCount() == 3);

        delete widget;
        delete lateService;
        delete lateModels;
    }

    // 错误终态：dataset 通道解析失败 → onDidReject → createSyntheticDocument 诊断文档
    // → ITextSnapshot 回读 → widget 错误横幅。证明两个新增契约都有真实生产消费端。
    {
        using namespace nextpilot::plotscope;
        auto *emptyModels = new dataengine::ModelService();
        auto *emptyService = new dataengine::DataEngineService(*emptyModels);

        dataengine::DatasetTextModelContentProvider textProvider(emptyModels);
        editor::TextModelResolverService modelService(nullptr, nullptr);
        for (const QString &scheme :
             {QStringLiteral("dataset"), QStringLiteral("file"), QStringLiteral("stream"), QStringLiteral("serial")})
            modelService.registerTextModelContentProvider(scheme, &textProvider);
        PlotEditorProvider provider(nullptr);
        provider.setTextModelService(&modelService);

        const QString path = dir.filePath(QStringLiteral("reject-channel.psplot"));
        const QByteArray json = R"({
            "version":1,"name":"解析失败",
            "pages":[{"id":"p1","title":"错误通道",
              "root":{"kind":"subplot","subplot":{"id":"c1","chartType":"timeseries","title":"ch",
                "datasetOrigin":"ghost","channels":["imu.x"]}}}]
        })";
        {
            QFile f(path);
            CHECK(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            f.write(json);
        }
        QWidget *widget = provider.createEditor(refFor(path), nullptr);
        auto *editor = qobject_cast<PlotEditorWidget *>(widget);
        CHECK(editor != nullptr);
        CHECK(editor->loadError().isEmpty());

        editor->setChartType(QStringLiteral("timeseries")); // 触发取数：dataset ghost → reject
        for (int i = 0; i < 20 && editor->loadError().isEmpty(); ++i)
        {
            QApplication::processEvents();
            QThread::msleep(10);
        }
        CHECK(editor->loadError().contains(QStringLiteral("cannot resolve resource")));
        auto *banner = widget->findChild<QLabel *>(QStringLiteral("plotLoadErrorBanner"));
        CHECK(banner != nullptr);
        CHECK(!banner->isHidden()); // setLoadError 已取消隐藏（widget 未 show 时用 isHidden 判定）
        CHECK(banner->text() == editor->loadError());

        delete widget;
        delete emptyService;
        delete emptyModels;
    }

    std::printf("test_plot_editor: ALL PASS\n");
}
