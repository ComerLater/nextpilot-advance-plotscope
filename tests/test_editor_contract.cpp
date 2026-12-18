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
