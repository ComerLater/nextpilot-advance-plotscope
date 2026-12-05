// Scintilla 编辑器贡献：lexer 工厂、语言推断、编辑器注册与文件读写冒烟。
#include "ScintillaEditorProvider.h"
#include "ScintillaEditorWidget.h"
#include "ScintillaLexerFactory.h"
#include "platform/theme/common/themeService.h"
#include "workbench/common/contributions.h"
#include "workbench/services/editor/browser/editorResolverService.h"

#include "Scintilla.h"
#include "SciLexer.h"

#include <QApplication>
#include <QEventLoop>
#include <QFile>
#include <QTimer>
#include <QTemporaryDir>
#include <QWidget>

#include <cstdio>
#include <cstdlib>

#define CHECK(cond)                                                                                                    \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(cond))                                                                                                   \
        {                                                                                                              \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                                       \
            std::exit(1);                                                                                              \
        }                                                                                                              \
    } while (0)

using namespace nextpilot::plotscope;

// 假主题服务：light/dark 两套 keyword 色，用于验证 widget 随主题切换刷新 Scintilla 样式。
// 未登记 token 返回洋红哨兵（与 WorkbenchThemeService::color 一致），以捕捉 widget 误用未登记 token。
class FakeThemeService final : public workbench::IThemeService
{
public:
    QString currentTheme() const override { return m_id; }
    QColor color(const QString &token) const override
    {
        const bool dark = m_id == QStringLiteral("dark");
        if (token == QStringLiteral("keyword"))
            return dark ? QColor(QStringLiteral("#569cd6")) : QColor(QStringLiteral("#0000ff"));
        if (token == QStringLiteral("editor.foreground"))
            return dark ? QColor(QStringLiteral("#d4d4d4")) : QColor(QStringLiteral("#333333"));
        if (token == QStringLiteral("editor.background"))
            return dark ? QColor(QStringLiteral("#1e1e1e")) : QColor(QStringLiteral("#ffffff"));
        if (token == QStringLiteral("editor.lineHighlightBackground"))
            return dark ? QColor(QStringLiteral("#282828")) : QColor(QStringLiteral("#eeeeee"));
        if (token == QStringLiteral("editor.selectionBackground"))
            return dark ? QColor(QStringLiteral("#264f78")) : QColor(QStringLiteral("#add6ff"));
        if (token == QStringLiteral("editorError.foreground"))
            return dark ? QColor(QStringLiteral("#f14c4c")) : QColor(QStringLiteral("#e51400"));
        if (token == QStringLiteral("tree.indentGuidesStroke"))
            return dark ? QColor(QStringLiteral("#585858")) : QColor(QStringLiteral("#a9a9a9"));
        // 与真实 WorkbenchThemeService 一致：未知 token → 洋红哨兵（而非无效色），
        // 这样 widget 若误用未登记 token，测试能当场发现。
        return QColor(QStringLiteral("#ff00ff"));
    }
    QMetaObject::Connection onDidChangeTheme(std::function<void(const QString &)> listener) override
    {
        m_listener = std::move(listener);
        return QMetaObject::Connection();
    }
    void switchTo(const QString &id)
    {
        m_id = id;
        if (m_listener)
            m_listener(id);
    }

private:
    QString m_id = QStringLiteral("dark");
    std::function<void(const QString &)> m_listener;
};

int main(int argc, char **argv)
{
    QApplication app(argc, argv);

    // 语言推断。
    CHECK(scintillaeditor::languageForPath(QStringLiteral("a.lua")) != nullptr);
    CHECK(scintillaeditor::languageForPath(QStringLiteral("A.PY")) != nullptr);
    CHECK(scintillaeditor::languageForPath(QStringLiteral("readme.txt")) == nullptr);

    // lexer 工厂：Lua / Python 生成 ILexer5，未知语言返回空。
    Scintilla::ILexer5 *lua = scintillaeditor::createLexer("lua");
    CHECK(lua != nullptr);
    Scintilla::ILexer5 *python = scintillaeditor::createLexer("python");
    CHECK(python != nullptr);
    CHECK(scintillaeditor::createLexer("rust") == nullptr);

    // 编辑能力配置：折叠属性 + marker + 缩进引导线 + 括号高亮，均须真实下发到 Scintilla。
    {
        QTemporaryDir cfgDir;
        CHECK(cfgDir.isValid());
        const QString cfgPath = cfgDir.path() + QStringLiteral("/fold.lua");
        {
            QFile f(cfgPath);
            CHECK(f.open(QIODevice::WriteOnly));
            CHECK(f.write("if x then\n  local y = 1\nend\n") > 0);
        }
        workbench::IResourceEditorInput cfgRef{cfgPath, QStringLiteral("text/plain"), QStringLiteral("fold.lua")};
        scintillaeditor::ScintillaEditorWidget editor(nullptr, cfgRef);
        CHECK(editor.send(SCI_GETINDENTATIONGUIDES) == SC_IV_REAL);
        CHECK(editor.send(SCI_GETMARGINTYPEN, 1) == SC_MARGIN_SYMBOL);
        CHECK(editor.send(SCI_GETMARGINSENSITIVEN, 1) == 1);
        // 折叠 marker 已定义：读回的符号须等于设定的 BOXPLUS（非 EMPTY）。
        CHECK(editor.send(SCI_MARKERSYMBOLDEFINED, SC_MARKNUM_FOLDER) == SC_MARK_BOXPLUS);
        // ILexer5 强制着色后，lexer 应算出折叠头（"if x then" 行带 HEADERFLAG）。
        editor.send(SCI_COLOURISE, 0, static_cast<sptr_t>(-1));
        CHECK(editor.send(SCI_GETFOLDLEVEL, 0) & SC_FOLDLEVELHEADERFLAG);
    }

    // 主题皮肤跟随：构造时按 dark 取色，切到 light 后 widget 须实时刷新 Scintilla 样式。
    {
        QTemporaryDir themeDir;
        CHECK(themeDir.isValid());
        const QString themePath = themeDir.path() + QStringLiteral("/theme.lua");
        {
            QFile f(themePath);
            CHECK(f.open(QIODevice::WriteOnly));
            CHECK(f.write("local x = 1\n") > 0);
        }
        FakeThemeService theme;
        workbench::IResourceEditorInput themeRef{themePath, QStringLiteral("text/plain"), QStringLiteral("theme.lua")};
        scintillaeditor::ScintillaEditorWidget editor(&theme, themeRef);
        // 折行（对位 editor.action.toggleWordWrap）：默认关闭，切换后为 SC_WRAP_WORD。
        CHECK(!editor.isWordWrap());
        CHECK(editor.toggleWordWrap());
        CHECK(editor.send(SCI_GETWRAPMODE) == SC_WRAP_WORD);
        CHECK(!editor.toggleWordWrap());
        CHECK(editor.send(SCI_GETWRAPMODE) == SC_WRAP_NONE);
        // colorToScintilla 以 0xRRGGBB 下发；dark keyword 为 #569CD6。
        CHECK(editor.send(SCI_STYLEGETFORE, SCE_LUA_WORD) == 0x569CD6);
        theme.switchTo(QStringLiteral("light"));
        // 切 light 后 keyword 应变为 #0000FF，证明 onDidChangeTheme → applyTheme 生效。
        CHECK(editor.send(SCI_STYLEGETFORE, SCE_LUA_WORD) == 0x0000FF);
        // 背景（STYLE_DEFAULT）同样从 dark #1E1E1E → light #FFFFFF。
        CHECK(editor.send(SCI_STYLEGETBACK, STYLE_DEFAULT) == 0xFFFFFF);
        // 运算符用已登记 token（editor.foreground），不得取到洋红哨兵 #FF00FF。
        CHECK(editor.send(SCI_STYLEGETFORE, SCE_LUA_OPERATOR) == 0x333333);
        // 当前行高亮用已登记 token（editor.lineHighlightBackground），light 为 #EEEEEE。
        CHECK(editor.send(SCI_GETCARETLINEBACK) == 0xEEEEEE);
    }

    // provider 只接 .lua/.py。
    scintillaeditor::ScintillaEditorProvider provider(nullptr);
    workbench::IResourceEditorInput luaRef{QStringLiteral("x.lua"), QStringLiteral("text/plain"),
                                           QStringLiteral("x.lua")};
    workbench::IResourceEditorInput txtRef{QStringLiteral("x.txt"), QStringLiteral("text/plain"),
                                           QStringLiteral("x.txt")};
    CHECK(provider.canOpen(luaRef));
    CHECK(!provider.canOpen(txtRef));

    // 真实文件读写：建临时 .lua，写入内容，加载后 save 往返。
    // 保存语义下沉到 EditorInput（对位 VSCode）：验证 createInput → input.save() → 落盘 → 清脏。
    QTemporaryDir dir;
    CHECK(dir.isValid());
    const QString path = dir.path() + QStringLiteral("/sample.lua");
    {
        QFile f(path);
        CHECK(f.open(QIODevice::WriteOnly));
        CHECK(f.write("local x = 1\n") > 0);
    }
    workbench::IResourceEditorInput ref{path, QStringLiteral("text/plain"), QStringLiteral("sample.lua")};
    auto input = provider.createInput(ref);
    CHECK(input != nullptr);
    CHECK(!input->isDirty());
    QWidget *widget = provider.createView(input, ref, nullptr);
    CHECK(widget != nullptr);
    CHECK(input->save());
    {
        QFile f(path);
        CHECK(f.open(QIODevice::ReadOnly));
        CHECK(f.readAll() == QByteArray("local x = 1\n"));
    }
    CHECK(!input->isDirty());
    // A2（对位 VSCode AbstractTextResourceEditorInput.doSave(saveAs=true)）：
    // saveAs 落盘到新资源并返回"新资源身份的输入"，旧输入保持身份不变。
    {
        const QString asPath = dir.path() + QStringLiteral("/as.lua");
        workbench::IResourceEditorInput asRef{asPath, QStringLiteral("text/plain"), QStringLiteral("as.lua")};
        auto savedAs = input->saveAs(asRef);
        CHECK(savedAs != nullptr);
        CHECK(savedAs->resource().resource == asPath);
        CHECK(input->resource().resource == path); // 旧输入身份不变（基准返回新 input）
        QFile f(asPath);
        CHECK(f.open(QIODevice::ReadOnly));
        CHECK(f.readAll() == QByteArray("local x = 1\n"));
        // 只读能力位（对位基准 EditorInput.isReadonly/capabilities）：正常文件无能力位。
        CHECK(!workbench::hasCapability(savedAs->capabilities(), workbench::EditorInputCapabilities::Readonly));
    }
    delete widget;

    // 编辑器解析优先级（产品决策）：.py/.lua 都归 Scintilla(priority 20)，
    // 高于 Lua 编辑器(10)与内置文本编辑器(0)。验证 priority 降序选取。
    workbench::EditorResolverService resolver;
    workbench::IExtensionContributions builtin;
    workbench::IWebviewEditor textEditor;
    textEditor.viewType = QStringLiteral("workbench.editor.text");
    workbench::ContributedEditorSelector textSel;
    textSel.mime = QStringLiteral("text/plain");
    textEditor.selector.append(textSel);
    builtin.customEditors.append(textEditor);
    resolver.declare(builtin, QStringLiteral("core.workbench.files"));

    workbench::IExtensionContributions doc;
    workbench::IWebviewEditor scintillaEditor;
    scintillaEditor.viewType = QStringLiteral("editor.scintilla");
    workbench::ContributedEditorSelector pySel;
    pySel.filenamePattern = QStringLiteral("*.py");
    scintillaEditor.selector.append(pySel);
    workbench::ContributedEditorSelector sciLuaSel;
    sciLuaSel.filenamePattern = QStringLiteral("*.lua");
    scintillaEditor.selector.append(sciLuaSel);
    scintillaEditor.priority = 20;
    doc.customEditors.append(scintillaEditor);
    workbench::IWebviewEditor luaEditor;
    luaEditor.viewType = QStringLiteral("editor.lua");
    workbench::ContributedEditorSelector luaSel;
    luaSel.filenamePattern = QStringLiteral("*.lua");
    luaEditor.selector.append(luaSel);
    luaEditor.priority = 10;
    doc.customEditors.append(luaEditor);
    CHECK(resolver.validate(doc, QStringLiteral("core.scintillaEditor")));
    resolver.declare(doc, QStringLiteral("core.scintillaEditor"));

    // 注册 provider（resolveEditor 要求 provider 在位且 canOpen 为真）。
    scintillaeditor::ScintillaEditorProvider resolverProvider(nullptr);
    auto registration = resolver.registerEditor(QStringLiteral("editor.scintilla"), &resolverProvider,
                                                QStringLiteral("core.scintillaEditor"));
    CHECK(registration != nullptr);
    // Lua 编辑器只需占位 provider 让 resolveEditor 认它（canOpen 恒真）。
    struct AnyProvider : workbench::CustomTextEditorProvider
    {
        bool canOpen(const workbench::IResourceEditorInput &) const override { return true; }
        QWidget *createEditor(const workbench::IResourceEditorInput &, QWidget *) override { return nullptr; }
    } anyProvider;
    CHECK(resolver.registerEditor(QStringLiteral("editor.lua"), &anyProvider, QStringLiteral("core.scintillaEditor")) !=
          nullptr);

    workbench::IResourceEditorInput pyRef{QStringLiteral("x.py"), QStringLiteral("text/plain"), QStringLiteral("x.py")};
    CHECK(resolver.resolveEditor(pyRef) == QStringLiteral("editor.scintilla"));
    CHECK(resolver.resolveEditor(luaRef) == QStringLiteral("editor.scintilla"));

    // 多视图双向同步（仓内 §同文档多视图写死 150ms 防抖）：同一资源两个视图，
    // 编辑其中一个，防抖到点后另一个须对齐到共享模型，且选区/undo 保留。
    {
        QTemporaryDir syncDir;
        CHECK(syncDir.isValid());
        const QString syncPath = syncDir.path() + QStringLiteral("/sync.lua");
        {
            QFile f(syncPath);
            CHECK(f.open(QIODevice::WriteOnly));
            CHECK(f.write("local a = 1\n") > 0);
        }
        workbench::IResourceEditorInput syncRef{syncPath, QStringLiteral("text/plain"), QStringLiteral("sync.lua")};
        scintillaeditor::ScintillaEditorProvider syncProvider(nullptr);
        auto shared = syncProvider.createInput(syncRef);
        auto *view1 =
            static_cast<scintillaeditor::ScintillaEditorWidget *>(syncProvider.createView(shared, syncRef, nullptr));
        auto *view2 =
            static_cast<scintillaeditor::ScintillaEditorWidget *>(syncProvider.createView(shared, syncRef, nullptr));
        CHECK(view1 != nullptr && view2 != nullptr);
        // view2 设一个选区，验证同步后保留。
        view2->send(SCI_SETSELECTIONSTART, 3);
        view2->send(SCI_SETSELECTIONEND, 7);
        // 编辑 view1：在末尾插入文本（真实编辑路径）触发 savePointChanged → dirty → syncViews。
        const QByteArray appended = "local b = 2\n";
        const sptr_t end = view1->send(SCI_GETLENGTH);
        view1->send(SCI_INSERTTEXT, static_cast<uptr_t>(end), reinterpret_cast<sptr_t>(appended.constData()));
        const QByteArray edited = view1->content();
        // 等 250ms 让防抖到点。
        QEventLoop loop;
        QTimer::singleShot(250, &loop, &QEventLoop::quit);
        loop.exec();
        // view2 内容须与模型一致（view1 的编辑内容）。
        CHECK(view2->content() == edited);
        // view2 选区须保留在 (3,7)。
        CHECK(view2->send(SCI_GETSELECTIONSTART) == 3);
        CHECK(view2->send(SCI_GETSELECTIONEND) == 7);
        delete view1;
        delete view2;
    }

    // 查找/替换（对位 VSCode FindController）：find 选中、matchesCount 计数、replaceAll 全量替换。
    {
        QTemporaryDir findDir;
        CHECK(findDir.isValid());
        const QString findPath = findDir.path() + QStringLiteral("/find.lua");
        {
            QFile f(findPath);
            CHECK(f.open(QIODevice::WriteOnly));
            CHECK(f.write("local a = 1\nlocal b = 2\n") > 0);
        }
        workbench::IResourceEditorInput findRef{findPath, QStringLiteral("text/plain"), QStringLiteral("find.lua")};
        scintillaeditor::ScintillaEditorWidget editor(nullptr, findRef);
        CHECK(editor.matchesCount(QStringLiteral("local"), 0) == 2);
        CHECK(editor.find(QStringLiteral("local"), false, 0));
        CHECK(editor.selectedText() == QStringLiteral("local"));
        CHECK(editor.replaceAll(QStringLiteral("local"), QStringLiteral("global"), 0) == 2);
        CHECK(editor.content() == QByteArray("global a = 1\nglobal b = 2\n"));
        CHECK(editor.matchesCount(QStringLiteral("local"), 0) == 0);
        // 大小写敏感：SCFIND_MATCHCASE 下 "GLOBAL" 不匹配 "global"。
        CHECK(editor.matchesCount(QStringLiteral("GLOBAL"), SCFIND_MATCHCASE) == 0);
        CHECK(editor.matchesCount(QStringLiteral("GLOBAL"), 0) == 2);
    }

    std::printf("[scintilla-editor] all checks passed\n");
    return 0;
}
