// 绘图页 customEditor 契约：声明/注册/资源匹配/四语义/撤销/工作台运行。
#include "PlotEditorProvider.h"
#include "PlotEditorWidget.h"
#include "product.h"
#include "workbench.h"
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

        const IResourceEditorInput plotRef = refFor(QStringLiteral("/tmp/frame.psplot"));
        QWidget *opened = workbench.editorService()->openEditor(QString::fromLatin1(kViewType), plotRef);
        CHECK(opened != nullptr);
        CHECK(dynamic_cast<PlotEditorWidget *>(opened) != nullptr);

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
