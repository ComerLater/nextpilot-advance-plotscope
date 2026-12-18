// test_editor_contract.cpp —— ICodeEditor 契约面回归（对位 VSCode 1.148.0
// editor/browser/editorBrowser.ts 的 ICodeEditor 成员）：
// 本轮覆盖五组——模型与内容（getValue/setValue/onDidChangeModelContent）、
// 位置与选区（getPosition/setPosition/getSelections/setSelections/onDidChangeCursorSelection）、
// 可见区与滚动（getScrollTop/getVisibleRanges/onDidScrollChange）、
// 编辑与撤销（executeEdits/pushUndoStop/popUndoStop）。
// 断言都经 editor::ICodeEditor 基类指针调用，确保成员落在契约面而非实现类私有面。
// 模式沿用 test_editor_word_highlighter（QApplication 静态实例 + offscreen + 直接构造 widget）。

#include <QApplication>
#include <QEventLoop>
#include <QFile>
#include <QTemporaryDir>

#include "Scintilla.h"
#include "doctest_compat.h"
#include "editor/browser/editorBrowser.h"
#include "editor/browser/widget/scintilla/ScintillaEditorWidget.h"
#include "editor/common/core/editOperation.h"

namespace {

namespace scintillaeditor = nextpilot::plotscope::scintillaeditor;
namespace editor = nextpilot::plotscope::editor;
namespace workbench = nextpilot::plotscope::workbench;

QApplication *app()
{
    static char _arg0[] = "test";
    static char *_argv[] = {_arg0};
    static int _argc = 1;
    static QApplication application(_argc, _argv);
    return &application;
}

workbench::IResourceEditorInput makeRef(const QTemporaryDir &dir, const char *name, const QByteArray &content)
{
    const QString path = dir.filePath(QLatin1String(name));
    QFile f(path);
    f.open(QIODevice::WriteOnly | QIODevice::Truncate);
    f.write(content);
    f.close();
    return workbench::IResourceEditorInput{path, QStringLiteral("text/plain"), QStringLiteral("contract.cpp")};
}

// Scintilla 的通知走 idle：编程改可视区/选区后要让事件循环转几圈才拿得到。
void pump()
{
    for (int i = 0; i < 20; ++i)
        QApplication::processEvents(QEventLoop::AllEvents, 10);
}

// QApplication 必须先于任何 QWidget 构造：基类夹具在成员之前跑，承载这一步。
struct Fixture
{
    Fixture() { (void)app(); }
};

struct TestEditor : Fixture
{
    explicit TestEditor(const QByteArray &text) : ref(makeRef(dir, "contract.cpp", text))
    {
        editorWidget.applyModelText(text);
        editorWidget.show();
        pump();
    }

    QTemporaryDir dir;
    workbench::IResourceEditorInput ref;
    scintillaeditor::ScintillaEditorWidget editorWidget{nullptr, ref, nullptr, nullptr};
};

} // namespace

TEST_CASE("ICodeEditor 契约：getValue/setValue 与内容事件")
{
    TestEditor t("alpha\nbeta\ngamma\n");
    editor::ICodeEditor *codeEditor = &t.editorWidget;

    CHECK(codeEditor->getValue() == QStringLiteral("alpha\nbeta\ngamma\n"));

    int contentEvents = 0;
    std::unique_ptr<nextpilot::plotscope::base::IDisposable> subscription =
        codeEditor->onDidChangeModelContent([&contentEvents]() { ++contentEvents; });
    REQUIRE(subscription != nullptr);

    codeEditor->setValue(QStringLiteral("one\ntwo\n"));
    CHECK(codeEditor->getValue() == QStringLiteral("one\ntwo\n"));
    // 基准 ITextModel 事件不分写入来源，置值同样通知。
    CHECK(contentEvents >= 1);

    const int afterSetValue = contentEvents;
    subscription->dispose();
    codeEditor->setValue(QStringLiteral("three\n"));
    // 退订走 dispose（对位基准 Event 的 dispose 语义：LambdaDisposable 析构不自动撤销）。
    CHECK(contentEvents == afterSetValue);
}

TEST_CASE("ICodeEditor 契约：位置与选区")
{
    TestEditor t("alpha\nbeta\ngamma\n");
    editor::ICodeEditor *codeEditor = &t.editorWidget;

    codeEditor->setPosition(editor::core::Position{2, 3});
    const editor::core::Position position = codeEditor->getPosition();
    CHECK(position.lineNumber == 2);
    CHECK(position.column == 3);

    codeEditor->setSelection(editor::core::Selection(1, 2, 1, 5));
    const QList<editor::core::Selection> selections = codeEditor->getSelections();
    REQUIRE(selections.size() == 1);
    CHECK(selections.first().selectionStartLineNumber() == 1);
    CHECK(selections.first().selectionStartColumn() == 2);
    CHECK(selections.first().positionColumn() == 5);

    int selectionEvents = 0;
    auto subscription = codeEditor->onDidChangeCursorSelection([&selectionEvents]() { ++selectionEvents; });
    REQUIRE(subscription != nullptr);
    codeEditor->setSelections({editor::core::Selection(3, 1, 3, 4)});
    CHECK(selectionEvents >= 1);
    const QList<editor::core::Selection> updated = codeEditor->getSelections();
    REQUIRE(updated.size() == 1);
    CHECK(updated.first().selectionStartLineNumber() == 3);
    CHECK(updated.first().positionColumn() == 4);
}

TEST_CASE("ICodeEditor 契约：可见区与滚动")
{
    QByteArray text;
    for (int i = 0; i < 400; ++i)
        text += "line " + QByteArray::number(i) + "\n";
    TestEditor t(text);
    editor::ICodeEditor *codeEditor = &t.editorWidget;

    CHECK(codeEditor->getScrollTop() == 0);
    const QList<editor::core::Range> ranges = codeEditor->getVisibleRanges();
    REQUIRE(ranges.size() == 1);
    CHECK(ranges.first().startLineNumber == 1);
    CHECK(ranges.first().startColumn == 1);
    CHECK(ranges.first().endLineNumber >= 1);

    int scrollEvents = 0;
    auto subscription = codeEditor->onDidScrollChange([&scrollEvents]() { ++scrollEvents; });
    REQUIRE(subscription != nullptr);
    t.editorWidget.send(SCI_SETFIRSTVISIBLELINE, 120);
    pump();
    CHECK(codeEditor->getScrollTop() == 120);
    CHECK(scrollEvents >= 1);
    // 滚动后可见区起点跟随首可见行（0 基 120 → 行 121）。
    const QList<editor::core::Range> scrolled = codeEditor->getVisibleRanges();
    REQUIRE(scrolled.size() == 1);
    CHECK(scrolled.first().startLineNumber == 121);
}

TEST_CASE("ICodeEditor 契约：executeEdits 整批一个撤销单元")
{
    TestEditor t("alpha\nbeta\ngamma\n");
    editor::ICodeEditor *codeEditor = &t.editorWidget;

    QList<editor::core::ISingleEditOperation> edits;
    editor::core::ISingleEditOperation first;
    first.range = editor::core::Range(1, 1, 1, 6);
    first.text = QStringLiteral("ALPHA");
    edits.append(first);
    editor::core::ISingleEditOperation second;
    second.range = editor::core::Range(3, 1, 3, 6);
    second.text = QStringLiteral("GAMMA");
    edits.append(second);

    CHECK(codeEditor->executeEdits(QStringLiteral("test.batch"), edits));
    CHECK(codeEditor->getValue() == QStringLiteral("ALPHA\nbeta\nGAMMA\n"));

    // 空批次不下发（对位基准 executeEdits 空数组直接返回）。
    CHECK_FALSE(codeEditor->executeEdits(QStringLiteral("test.batch"), {}));

    // 整批可一次撤销回原状（批次外无孤立撤销单元）。
    codeEditor->getModel()->undo();
    CHECK(codeEditor->getValue() == QStringLiteral("alpha\nbeta\ngamma\n"));
}

TEST_CASE("ICodeEditor 契约：pushUndoStop/popUndoStop 配对承载撤销单元")
{
    TestEditor t("alpha\nbeta\n");
    editor::ICodeEditor *codeEditor = &t.editorWidget;

    CHECK(codeEditor->pushUndoStop());
    t.editorWidget.send(SCI_INSERTTEXT, 0, reinterpret_cast<sptr_t>("X\n"));
    CHECK(codeEditor->popUndoStop());
    CHECK(codeEditor->getValue() == QStringLiteral("X\nalpha\nbeta\n"));

    codeEditor->getModel()->undo();
    CHECK(codeEditor->getValue() == QStringLiteral("alpha\nbeta\n"));
}

// ---- 装饰组（对位 ICodeEditor 装饰面 :672/:1059/:1064/:1077/:1343）----

TEST_CASE("ICodeEditor 契约：deltaDecorations 增删查与 id 回收")
{
    TestEditor t("alpha\nbeta\ngamma\n");
    editor::ICodeEditor *codeEditor = &t.editorWidget;

    int events = 0;
    auto sub = codeEditor->onDidChangeModelDecorations([&events]() { ++events; });
    REQUIRE(sub != nullptr);

    editor::IModelDeltaDecoration first;
    first.range = editor::core::Range(1, 1, 1, 6);
    first.options.className = QStringLiteral("hl");
    editor::IModelDeltaDecoration second;
    second.range = editor::core::Range(3, 1, 3, 6);
    second.options.className = QStringLiteral("hl");

    const QStringList ids = codeEditor->deltaDecorations({}, {first, second});
    REQUIRE(ids.size() == 2);
    CHECK(events == 1);

    // 经基类指针查询：按行、按区间反查都命中，options 指向落表值。
    CHECK(codeEditor->getLineDecorations(1).size() == 1);
    CHECK(codeEditor->getLineDecorations(2).isEmpty());
    CHECK(codeEditor->getDecorationsInRange(editor::core::Range(1, 1, 3, 6)).size() == 2);
    CHECK(codeEditor->getLineDecorations(1).first().options->className == QStringLiteral("hl"));

    // 回收一个 id：该行不再命中，事件再发一次。
    codeEditor->deltaDecorations({ids.first()}, {});
    CHECK(codeEditor->getLineDecorations(1).isEmpty());
    CHECK(codeEditor->getLineDecorations(3).size() == 1);
    CHECK(events == 2);

    // 重复删除不存在的 id 幂等：不新增事件、不改表。
    codeEditor->deltaDecorations({ids.first()}, {});
    CHECK(events == 2);
    CHECK(codeEditor->getLineDecorations(3).size() == 1);
}

TEST_CASE("ICodeEditor 契约：changeDecorations 经 accessor 批量增删，整批一次事件")
{
    TestEditor t("alpha\nbeta\n");
    editor::ICodeEditor *codeEditor = &t.editorWidget;

    int events = 0;
    auto sub = codeEditor->onDidChangeModelDecorations([&events]() { ++events; });
    REQUIRE(sub != nullptr);

    QString added;
    codeEditor->changeDecorations([&added](editor::IModelDecorationsChangeAccessor &accessor) {
        editor::IModelDeltaDecoration delta;
        delta.range = editor::core::Range(2, 1, 2, 5);
        delta.options.className = QStringLiteral("mark");
        added = accessor.addDecoration(delta);
    });
    CHECK_FALSE(added.isEmpty());
    CHECK(codeEditor->getLineDecorations(2).size() == 1);
    // 整批（本例一次 add）完成后只发一次事件。
    CHECK(events == 1);

    codeEditor->changeDecorations(
        [&added](editor::IModelDecorationsChangeAccessor &accessor) { accessor.removeDecoration(added); });
    CHECK(codeEditor->getLineDecorations(2).isEmpty());
    CHECK(events == 2);
}

// ---- 选项组（对位 ICodeEditor 选项面 :647/:905/:910/:915，updateOptions 承 editorCommon.ts:250）----

TEST_CASE("ICodeEditor 契约：选项读默认、改值经基类指针可达并发事件")
{
    TestEditor t("alpha\nbeta\n");
    editor::ICodeEditor *codeEditor = &t.editorWidget;

    // 默认：未 updateOptions 时 raw 全空，getOption 取不到值。
    const editor::config::IEditorOptions initial = codeEditor->getRawOptions();
    CHECK_FALSE(initial.readOnly.has_value());
    const std::any none = codeEditor->getOption(editor::config::EditorOption::readOnly);
    CHECK_FALSE(none.has_value());
    CHECK(&codeEditor->getOptions() != nullptr);

    int events = 0;
    auto sub = codeEditor->onDidChangeConfiguration([&events]() { ++events; });
    REQUIRE(sub != nullptr);

    editor::config::IEditorOptions patch;
    patch.readOnly = true;
    patch.ariaLabel = QStringLiteral("code cell");
    codeEditor->updateOptions(patch);

    // 经基类指针读回：raw 反映传入值，computed 按 EditorOption 取生效值。
    const editor::config::IEditorOptions raw = codeEditor->getRawOptions();
    REQUIRE(raw.readOnly.has_value());
    CHECK(*raw.readOnly == true);
    REQUIRE(raw.ariaLabel.has_value());
    CHECK(*raw.ariaLabel == QStringLiteral("code cell"));

    const std::any ro = codeEditor->getOption(editor::config::EditorOption::readOnly);
    REQUIRE(ro.has_value());
    CHECK(std::any_cast<bool>(ro) == true);
    const std::any label = codeEditor->getOption(editor::config::EditorOption::ariaLabel);
    REQUIRE(label.has_value());
    CHECK(std::any_cast<QString>(label) == QStringLiteral("code cell"));

    // getOptions() 的计算视图与 getOption 一致。
    const std::any viaOptions = codeEditor->getOptions().get(editor::config::EditorOption::readOnly);
    REQUIRE(viaOptions.has_value());
    CHECK(std::any_cast<bool>(viaOptions) == true);
    CHECK(events == 1);

    // 再次 updateOptions 仅改部分项：未提及的项保留，事件再发一次。
    editor::config::IEditorOptions patch2;
    patch2.readOnly = false;
    codeEditor->updateOptions(patch2);
    CHECK(std::any_cast<bool>(codeEditor->getOption(editor::config::EditorOption::readOnly)) == false);
    CHECK(codeEditor->getRawOptions().ariaLabel.has_value());
    CHECK(events == 2);
}
