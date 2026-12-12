// Scintilla 编辑器贡献：lexer 工厂、语言推断、编辑器注册与文件读写冒烟。
#include "ScintillaEditorContribution.h"
#include "ScintillaEditorProvider.h"
#include "ScintillaEditorWidget.h"
#include "ScintillaLexerFactory.h"
#include "editor/common/languageService.h"
#include "platform/commands/common/commands.h"
#include "platform/files/common/files.h"
#include "platform/instantiation/common/instantiation.h"
#include "platform/theme/common/themeService.h"
#include "workbench/common/contributions.h"
#include "workbench/services/editor/browser/editorResolverService.h"
#include "workbench/services/statusbar/browser/statusbar.h"

#include "Scintilla.h"
#include "SciLexer.h"

#include <QApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QTimer>
#include <QTemporaryDir>
#include <QWidget>

#include <cstdio>
#include <cstdlib>
#include <memory>

#include "doctest_compat.h"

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

// 假状态栏服务：记录 updateEntry/flash 调用，验证 widget 的光标位置推送与外部变更提示。
// 只实现接口面（addEntry 返回空句柄即可）；声明式 registerSpec 由 contribution 负责，不在此测。
class FakeStatusbarService final : public workbench::IStatusbarService
{
public:
    workbench::IStatusbarEntryAccessor *addEntry(const workbench::IStatusbarEntry &, const QString &,
                                                 workbench::StatusbarAlignment, int) override
    {
        return nullptr;
    }
    bool isEntryVisible(const QString &) const override { return true; }
    void updateEntryVisibility(const QString &, bool) override {}
    base::IDisposable *overrideEntry(const QString &, const workbench::IStatusbarEntry &) override { return nullptr; }
    base::IDisposable *overrideStyle(const workbench::IStatusbarStyleOverride &) override { return nullptr; }
    void focus(bool) override {}
    void focusNextEntry() override {}
    void focusPreviousEntry() override {}
    bool isEntryFocused() const override { return false; }
    void updateEntry(const QString &id, const QString &text) override
    {
        m_lastId = id;
        m_lastText = text;
        ++m_updateCount;
    }
    void flash(const QString &text) override
    {
        m_flashText = text;
        ++m_flashCount;
    }
    void dispose() override {}

    QString m_lastId;
    QString m_lastText;
    int m_updateCount = 0;
    QString m_flashText;
    int m_flashCount = 0;
};

// W50-5：Scintilla 不再自带后缀表，语言由 ILanguageService 判。本文件的产品路径都经它拿
// languageId，故测试给一份只含 lua/python 的语言服务，语义与 ScintillaEditorContribution 一致。
namespace {
workbench::LanguageService *scintillaLanguages()
{
    static workbench::LanguageService *languages = [] {
        auto *service = new workbench::LanguageService();
        workbench::ILanguageContribution lua;
        lua.id = QStringLiteral("lua");
        lua.extensions = {QStringLiteral(".lua")};
        service->registerLanguage(lua);
        workbench::ILanguageContribution python;
        python.id = QStringLiteral("python");
        python.extensions = {QStringLiteral(".py")};
        service->registerLanguage(python);
        return service;
    }();
    return languages;
}
} // namespace

TEST_CASE("test scintilla editor")
{
    static char _arg0[] = "test";
    static char *_argv[] = {_arg0};
    int _argc = 1;
    QApplication app(_argc, _argv);

    // lexer 工厂：只按 languageId 造（W50-5 起后缀→语言归 ILanguageService，
    // 本工厂不再自带 languageForPath 后缀表）。本产品语言集各生成 ILexer5，未知语言返回空。
    Scintilla::ILexer5 *lua = scintillaeditor::createLexer(QStringLiteral("lua"));
    CHECK(lua != nullptr);
    Scintilla::ILexer5 *python = scintillaeditor::createLexer(QStringLiteral("python"));
    CHECK(python != nullptr);
    // 扩语言：VSCode 内置语言 id → vendored Lexilla lexer。
    for (const char *id :
         {"c",   "cpp",  "csharp", "json", "jsonc", "yaml", "markdown",   "shellscript", "bash", "cmake",
          "css", "scss", "html",   "xml",  "sql",   "ini",  "properties", "makefile",    "diff", "bat"})
        CHECK(scintillaeditor::createLexer(QString::fromLatin1(id)) != nullptr);
    CHECK(scintillaeditor::createLexer(QStringLiteral("rust")) == nullptr);
    CHECK(scintillaeditor::createLexer(QStringLiteral("plaintext")) == nullptr);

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
        scintillaeditor::ScintillaEditorWidget editor(nullptr, cfgRef, nullptr, nullptr, scintillaLanguages());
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
        scintillaeditor::ScintillaEditorWidget editor(&theme, themeRef, nullptr, nullptr, scintillaLanguages());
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

    // W50-5：Scintilla 接管所有本地文件（scheme=file），语言只决定 lexer、不决定能否打开。
    scintillaeditor::ScintillaEditorProvider provider(nullptr, nullptr, nullptr, nullptr, scintillaLanguages());
    workbench::IResourceEditorInput luaRef{QStringLiteral("x.lua"), QStringLiteral("text/plain"),
                                           QStringLiteral("x.lua")};
    workbench::IResourceEditorInput txtRef{QStringLiteral("x.txt"), QStringLiteral("text/plain"),
                                           QStringLiteral("x.txt")};
    CHECK(provider.canOpen(luaRef));
    CHECK(provider.canOpen(txtRef));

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
    // B1 回归：widget 已随页签销毁，但 input 仍被 provider 持有；save listener 必须以
    // QPointer 守卫使其自动失效，否则此处 save → notifySaved 回调悬垂 widget 会崩溃。
    CHECK(input->save());
    CHECK(!input->isDirty());

    // 编辑器选型（对位基准三档）：内置文本编辑器是 builtin 兜底，Scintilla 与 Lua 编辑器
    // 同为 default，先声明的 default 命中即用——所以 .py/.lua 都落到 Scintilla。
    workbench::EditorResolverService resolver;
    workbench::IExtensionContributions builtin;
    workbench::IWebviewEditor textEditor;
    textEditor.viewType = QStringLiteral("workbench.editor.text");
    workbench::ContributedEditorSelector textSel;
    textSel.mime = QStringLiteral("text/plain");
    textEditor.selector.append(textSel);
    textEditor.priority = workbench::EditorPriority::Builtin;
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
    scintillaEditor.priority = workbench::EditorPriority::Default;
    doc.customEditors.append(scintillaEditor);
    workbench::IWebviewEditor luaEditor;
    luaEditor.viewType = QStringLiteral("editor.lua");
    workbench::ContributedEditorSelector luaSel;
    luaSel.filenamePattern = QStringLiteral("*.lua");
    luaEditor.selector.append(luaSel);
    luaEditor.priority = workbench::EditorPriority::Default;
    doc.customEditors.append(luaEditor);
    CHECK(resolver.validate(doc, QStringLiteral("core.scintillaEditor")));
    resolver.declare(doc, QStringLiteral("core.scintillaEditor"));

    // 注册 provider（resolveEditor 只认已注册 provider 的声明，不看 canOpen）。
    scintillaeditor::ScintillaEditorProvider resolverProvider(nullptr, nullptr, nullptr, nullptr, scintillaLanguages());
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
        scintillaeditor::ScintillaEditorProvider syncProvider(nullptr, nullptr, nullptr, nullptr, scintillaLanguages());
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
        scintillaeditor::ScintillaEditorWidget editor(nullptr, findRef, nullptr, nullptr, scintillaLanguages());
        CHECK(editor.matchesCount(QStringLiteral("local"), 0) == 2);
        CHECK(editor.find(QStringLiteral("local"), false, 0));
        CHECK(editor.selectedText() == QStringLiteral("local"));
        // B3 回归：previous 必须真正向后搜索。光标置于文末，previous 应命中第二行(12)、
        // 再 previous 命中第一行(0)；先前版本只换起点仍向前，会错误地继续往后/回绕。
        editor.send(SCI_GOTOPOS, editor.send(SCI_GETLENGTH));
        CHECK(editor.find(QStringLiteral("local"), true, 0));
        CHECK(editor.send(SCI_GETANCHOR) == 12);
        CHECK(editor.find(QStringLiteral("local"), true, 0));
        CHECK(editor.send(SCI_GETANCHOR) == 0);
        CHECK(editor.replaceAll(QStringLiteral("local"), QStringLiteral("global"), 0) == 2);
        CHECK(editor.content() == QByteArray("global a = 1\nglobal b = 2\n"));
        CHECK(editor.matchesCount(QStringLiteral("local"), 0) == 0);
        // 大小写敏感：SCFIND_MATCHCASE 下 "GLOBAL" 不匹配 "global"。
        CHECK(editor.matchesCount(QStringLiteral("GLOBAL"), SCFIND_MATCHCASE) == 0);
        CHECK(editor.matchesCount(QStringLiteral("GLOBAL"), 0) == 2);
    }

    // Ctrl+F / Ctrl+H 对位 VSCode 两条独立命令（findModel.ts FIND_IDS）：
    // actions.find 与 editor.action.startFindReplaceAction 都须由 contribution 注册，dispose 对称撤销。
    // 键位是 workbench 默认表的数据声明，见 workbench.cpp kDefaults（Ctrl+H → 后者）。
    {
        auto collection = std::make_shared<instantiation::ServiceCollection>();
        workbench::EditorResolverService resolver;
        FakeThemeService theme;
        FakeStatusbarService statusbar;
        collection->set(workbench::Extensions::EditorResolverService, &resolver);
        collection->set(workbench::Extensions::ThemeService, static_cast<workbench::IThemeService *>(&theme));
        collection->set(workbench::Extensions::StatusbarService,
                        static_cast<workbench::IStatusbarService *>(&statusbar));
        instantiation::InstantiationService services(collection);

        const QString findId = QStringLiteral("actions.find");
        const QString replaceId = QStringLiteral("editor.action.startFindReplaceAction");
        const bool findBefore = commands::commandsRegistry().hasHandler(findId);
        const bool replaceBefore = commands::commandsRegistry().hasHandler(replaceId);
        {
            scintillaeditor::ScintillaEditorContribution contribution(services.accessor());
            CHECK(commands::commandsRegistry().hasHandler(findId));
            CHECK(commands::commandsRegistry().hasHandler(replaceId));
            contribution.dispose();
            // IDisposable 必须显式 dispose() 才触发撤销 lambda；reset() 只 delete。
            CHECK(commands::commandsRegistry().hasHandler(findId) == findBefore);
            CHECK(commands::commandsRegistry().hasHandler(replaceId) == replaceBefore);
        }
    }

    // GUI 冒烟（铁律：改 UI 做冒烟）：Ctrl+H 全链路——命令执行 → handler 的 hasModel 判断
    // → revealFind(true) → 查找浮层可见且替换行展开。QAction→命令的键位映射属 workbench
    // 通用机制（Ctrl+F 既有使用已证明），此处验证业务链路与浮层呈现，不依赖 Xvfb 坐标。
    {
        QTemporaryDir guiDir;
        CHECK(guiDir.isValid());
        const QString guiPath = guiDir.path() + QStringLiteral("/gui.lua");
        {
            QFile f(guiPath);
            CHECK(f.open(QIODevice::WriteOnly));
            CHECK(f.write("local a = 1\n") > 0);
        }
        auto collection = std::make_shared<instantiation::ServiceCollection>();
        workbench::EditorResolverService resolver;
        FakeThemeService theme;
        FakeStatusbarService statusbar;
        collection->set(workbench::Extensions::EditorResolverService, &resolver);
        collection->set(workbench::Extensions::ThemeService, static_cast<workbench::IThemeService *>(&theme));
        collection->set(workbench::Extensions::StatusbarService,
                        static_cast<workbench::IStatusbarService *>(&statusbar));
        instantiation::InstantiationService services(collection);

        workbench::IResourceEditorInput guiRef{guiPath, QStringLiteral("text/plain"), QStringLiteral("gui.lua")};
        scintillaeditor::ScintillaEditorWidget editor(nullptr, guiRef, nullptr, nullptr, scintillaLanguages());
        CHECK(editor.hasModel());
        editor.show();
        editor.setFocus();
        QApplication::processEvents();
        CHECK(QApplication::focusWidget() == &editor);

        scintillaeditor::ScintillaEditorContribution contribution(services.accessor());
        QString cmdError;
        CHECK(commands::commandsRegistry().execute(QStringLiteral("editor.action.startFindReplaceAction"), &cmdError));
        QApplication::processEvents();

        QWidget *findWidget = editor.findChild<QWidget *>(QStringLiteral("editor.scintilla.findWidget"));
        CHECK(findWidget != nullptr);
        CHECK(findWidget->isVisible());
        QWidget *replaceLine = editor.findChild<QWidget *>(QStringLiteral("editor.scintilla.findWidget.replace"));
        CHECK(replaceLine != nullptr);
        CHECK(replaceLine->isVisible());
        contribution.dispose();
    }

    // 状态栏 Ln/Col（对位 VSCode 光标位置项）：widget 构造推初始位置，光标移动再推新位置。
    // 条目声明归 contribution；这里只验证 widget 走 IStatusbarService::updateEntry 推运行态文案。
    {
        QTemporaryDir sbDir;
        CHECK(sbDir.isValid());
        const QString sbPath = sbDir.path() + QStringLiteral("/status.lua");
        {
            QFile f(sbPath);
            CHECK(f.open(QIODevice::WriteOnly));
            CHECK(f.write("local x = 1\nlocal y = 2\n") > 0);
        }
        FakeStatusbarService sb;
        FakeThemeService sbTheme;
        workbench::IResourceEditorInput sbRef{sbPath, QStringLiteral("text/plain"), QStringLiteral("status.lua")};
        scintillaeditor::ScintillaEditorWidget editor(&sbTheme, sbRef, nullptr, &sb, scintillaLanguages());
        // 构造时 updateCursorStatus：光标在 (0,0) → Ln 1, Col 1。
        CHECK(sb.m_updateCount > 0);
        CHECK(sb.m_lastId == QStringLiteral("editor.scintilla.cursor"));
        CHECK(sb.m_lastText == QStringLiteral("Ln 1, Col 1"));
        // 移到第二行 "local y = 2" 的 'y'（绝对 offset = 12 + 6 = 18）→ Ln 2, Col 7。
        // SCI_GOTOPOS 触发 Scintilla 的 UpdateUi 通知 → updateUi 信号 → updateCursorStatus。
        editor.send(SCI_GOTOPOS, 18);
        QApplication::processEvents();
        CHECK(sb.m_lastText == QStringLiteral("Ln 2, Col 7"));
    }

    // 文件外部变更提示（对位 VSCode TextFileEditor.onDidFilesChange）：
    // 外部改写磁盘 → flash 提示；自身 save 写盘 → 不误报。
    {
        QTemporaryDir watchDir;
        CHECK(watchDir.isValid());
        const QString watchPath = watchDir.path() + QStringLiteral("/watch.lua");
        {
            QFile f(watchPath);
            CHECK(f.open(QIODevice::WriteOnly));
            CHECK(f.write("local x = 1\n") > 0);
        }
        FakeStatusbarService sb;
        FakeThemeService watchTheme;
        workbench::IResourceEditorInput watchRef{watchPath, QStringLiteral("text/plain"), QStringLiteral("watch.lua")};
        scintillaeditor::ScintillaEditorWidget editor(&watchTheme, watchRef, nullptr, &sb, scintillaLanguages());

        // 自身保存：不产生"外部变更"提示。
        CHECK(editor.save());
        QEventLoop loop;
        QTimer::singleShot(200, &loop, &QEventLoop::quit);
        loop.exec();
        CHECK(sb.m_flashCount == 0);

        // 外部改写磁盘：应触发 flash 提示。
        {
            QFile f(watchPath);
            CHECK(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            CHECK(f.write("local x = 999\n") > 0);
        }
        // 外部写盘的 fileChanged 是异步的：QFileSystemWatcher 在 macOS 走 FSEvents，
        // 事件投递延迟不固定，固定 300ms 在慢 runner 上会漏报（flaky）。
        // 按 test_file_explorer 的宽限期写法轮询到条件成立；超时仍走下面的原断言。
        QElapsedTimer flashWait;
        flashWait.start();
        while (flashWait.elapsed() < 2000 && sb.m_flashCount < 1)
            QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
        CHECK(sb.m_flashCount >= 1);
        CHECK(sb.m_flashText.contains(QStringLiteral("watch.lua")));
    }

    // 外部变更经 IFileService 契约消费（对位 VSCode TextFileEditor.onDidFilesChange）：
    // 注入 FileService 后，widget 走 watch/onDidFilesChange 而非自管 QFileSystemWatcher。
    {
        QTemporaryDir watchDir;
        CHECK(watchDir.isValid());
        const QString watchPath = watchDir.path() + QStringLiteral("/contract_watch.lua");
        {
            QFile f(watchPath);
            CHECK(f.open(QIODevice::WriteOnly));
            CHECK(f.write("local x = 1\n") > 0);
        }
        files::FileService fileService;
        int serviceChanges = 0;
        auto svcSub = fileService.onDidFilesChange()([&](const files::FileChangesEvent &) { ++serviceChanges; });

        FakeStatusbarService sb;
        FakeThemeService watchTheme;
        workbench::IResourceEditorInput watchRef{watchPath, QStringLiteral("text/plain"),
                                                 QStringLiteral("contract_watch.lua")};
        scintillaeditor::ScintillaEditorWidget editor(&watchTheme, watchRef, nullptr, &sb, scintillaLanguages());
        editor.setFileService(&fileService);

        // 外部改写：IFileService.watch 感知 → onDidFilesChange → widget flash。
        {
            QFile f(watchPath);
            CHECK(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            CHECK(f.write("local x = 777\n") > 0);
        }
        QElapsedTimer flashWait;
        flashWait.start();
        while (flashWait.elapsed() < 2000 && (sb.m_flashCount < 1 || serviceChanges < 1))
            QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
        CHECK(serviceChanges >= 1);  // 契约事件面真实发出
        CHECK(sb.m_flashCount >= 1); // widget 经契约消费并提示
        CHECK(sb.m_flashText.contains(QStringLiteral("contract_watch.lua")));
        svcSub->dispose();
    }

    std::printf("[scintilla-editor] all checks passed\n");
}
