// 绘图页 customEditor 契约：声明/注册/资源匹配/四语义/撤销/工作台运行。
#include "PlotEditorProvider.h"
#include "PlotEditorWidget.h"
#include "product.h"
#include "workbench.h"
#include "platform/actions/common/actions.h"
#include "platform/commands/common/commands.h"
#include "parts/editor/editorPart.h"
#include "workbench/common/editor/editorInput.h"
#include "workbench/services/editor/browser/editorResolverService.h"
#include "workbench/services/editor/common/editorService.h"

#include <QApplication>
#include <QFile>
#include <QTemporaryDir>

#include <cstdio>
#include <cstdlib>

#define CHECK(cond)                                                                                                    \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(cond))                                                                                                   \
        {                                                                                                              \
            std::fprintf(stderr, "[FAIL] %s:%d  %s\n", __FILE__, __LINE__, #cond);                                     \
            std::exit(1);                                                                                              \
        }                                                                                                              \
    } while (0)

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
    editor.priority = 10;
    doc.customEditors.append(editor);
    return doc;
}

} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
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
    CHECK(!provider.canOpen(refFor(QStringLiteral("/tmp/a.json"))));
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

    // 文档内多 plot 页签：一个 .psplot 的多页 = 多个图页签，标题取各页 title。
    {
        const QString multi = dir.filePath(QStringLiteral("multi.psplot"));
        const QByteArray json = R"({
            "version": 1, "name": "多页绘图",
            "pages": [
                {"id":"p1","title":"姿态角","root":{"kind":"canvas","canvas":{"id":"c1","viewType":"timeseries","title":"Roll"}}},
                {"id":"p2","title":"角速度","root":{"kind":"canvas","canvas":{"id":"c2","viewType":"timeseries","title":"Gyro"}}},
                {"id":"p3","title":"控制输出","root":{"kind":"canvas","canvas":{"id":"c3","viewType":"timeseries","title":"PWM"}}}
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

        widget.zoomIn();
        widget.zoomOut();
        widget.resetView();
        const int axesBefore = widget.axesCount();
        widget.splitHorizontal();
        CHECK(widget.axesCount() >= axesBefore);
        widget.splitVertical();
        CHECK(widget.axesCount() >= axesBefore);
        QApplication::processEvents();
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

        auto *resolver = workbench.editorResolver();
        CHECK(resolver != nullptr);
        CHECK(resolver->providerFor(QString::fromLatin1(kViewType)) != nullptr);
        CHECK(resolver->editorOwner(QString::fromLatin1(kViewType)) == QString::fromLatin1(kOwner));
        CHECK(resolver->resolveEditor(refFor(QStringLiteral("/tmp/frame.psplot"))) == QString::fromLatin1(kViewType));
        CHECK(resolver->resolveEditor(refFor(QStringLiteral("/tmp/notes.txt"))).isEmpty());

        // Ribbon「绘图」页按 VSCode contributes 契约就位：页/组在 MenuRegistry，
        // 按钮在 menubar/<page>，命令注册在 CommandsRegistry。
        auto &menus = menuRegistry();
        const QString plotMenu = MenuId::menubar(QStringLiteral("ribbon.page.plot"));
        const auto plotItems = menus.getMenuItems(plotMenu);
        CHECK(!plotItems.isEmpty());
        bool hasNewPage = false, hasExportPng = false, hasChartType = false;
        bool hasAB = false, hasBookmark = false, hasPan = false, hasSplitH = false, hasScreenshot = false;
        for (const RibbonMenuItem &item : plotItems)
        {
            if (item.command == QStringLiteral("plot.page.new"))
                hasNewPage = true;
            if (item.command == QStringLiteral("plot.export.png"))
                hasExportPng = true;
            if (item.command.startsWith(QStringLiteral("plot.type.")))
                hasChartType = true;
            if (item.command == QStringLiteral("plot.ab.toggle"))
                hasAB = true;
            if (item.command == QStringLiteral("plot.bookmark.add"))
                hasBookmark = true;
            if (item.command == QStringLiteral("plot.tool.pan"))
                hasPan = true;
            if (item.command == QStringLiteral("plot.layout.splitH"))
                hasSplitH = true;
            if (item.command == QStringLiteral("plot.screenshot"))
                hasScreenshot = true;
        }
        CHECK(hasNewPage);
        CHECK(hasExportPng);
        CHECK(hasChartType);
        CHECK(hasAB);
        CHECK(hasBookmark);
        CHECK(hasPan);
        CHECK(hasSplitH);
        CHECK(hasScreenshot);
        const auto groups = menus.menuGroupsOf(QStringLiteral("ribbon.page.plot"));
        CHECK(groups.size() >= 7); // 页面/布局/显示/交互/导出/图表类型/曲线与轴

        const IResourceEditorInput plotRef = refFor(QStringLiteral("/tmp/frame.psplot"));
        QWidget *opened = workbench.editorService()->openEditor(QString::fromLatin1(kViewType), plotRef);
        CHECK(opened != nullptr);
        auto *plotWidget = dynamic_cast<PlotEditorWidget *>(opened);
        CHECK(plotWidget != nullptr);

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
        const int marksBefore = plotWidget->bookmarkCount();
        execPlot(QStringLiteral("plot.bookmark.add"));
        CHECK(plotWidget->bookmarkCount() == marksBefore + 1);
        execPlot(QStringLiteral("plot.tool.pan"));
        CHECK(plotWidget->tool() == QStringLiteral("pan"));
        execPlot(QStringLiteral("plot.tool.zoomInMode"));
        CHECK(plotWidget->tool() == QStringLiteral("zoomIn"));
        execPlot(QStringLiteral("plot.tool.pan"));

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

    std::printf("test_plot_editor: ALL PASS\n");
    return 0;
}
