// Scintilla 编辑器贡献：lexer 工厂、语言推断、编辑器注册与文件读写冒烟。
#include "ScintillaEditorProvider.h"
#include "ScintillaLexerFactory.h"
#include "platform/theme/common/themeService.h"
#include "workbench/common/contributions.h"
#include "workbench/services/editor/browser/editorResolverService.h"

#include <QApplication>
#include <QFile>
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

    // provider 只接 .lua/.py。
    scintillaeditor::ScintillaEditorProvider provider(nullptr);
    workbench::IResourceEditorInput luaRef{QStringLiteral("x.lua"), QStringLiteral("text/plain"),
                                           QStringLiteral("x.lua")};
    workbench::IResourceEditorInput txtRef{QStringLiteral("x.txt"), QStringLiteral("text/plain"),
                                           QStringLiteral("x.txt")};
    CHECK(provider.canOpen(luaRef));
    CHECK(!provider.canOpen(txtRef));

    // 真实文件读写：建临时 .lua，写入内容，加载后 save 往返。
    QTemporaryDir dir;
    CHECK(dir.isValid());
    const QString path = dir.path() + QStringLiteral("/sample.lua");
    {
        QFile f(path);
        CHECK(f.open(QIODevice::WriteOnly));
        CHECK(f.write("local x = 1\n") > 0);
    }
    workbench::IResourceEditorInput ref{path, QStringLiteral("text/plain"), QStringLiteral("sample.lua")};
    QWidget *widget = provider.createEditor(ref, nullptr);
    CHECK(widget != nullptr);
    CHECK(!provider.isDirty());
    CHECK(provider.save(ref));
    {
        QFile f(path);
        CHECK(f.open(QIODevice::ReadOnly));
        CHECK(f.readAll() == QByteArray("local x = 1\n"));
    }
    delete widget;

    // 编辑器解析优先级（产品决策）：.py 归 Scintilla(priority 5)，.lua 仍归 Lua 编辑器(10)，
    // 内置文本编辑器(0)兜底。验证 priority 降序选取与语言分工。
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
    scintillaEditor.priority = 5;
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
    CHECK(resolver.resolveEditor(luaRef) == QStringLiteral("editor.lua"));

    std::printf("[scintilla-editor] all checks passed\n");
    return 0;
}
