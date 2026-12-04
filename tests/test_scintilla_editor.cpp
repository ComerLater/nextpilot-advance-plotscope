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

    // 编辑器解析：声明高 priority 后，.lua 资源解析到 Scintilla viewType。
    workbench::EditorResolverService resolver;
    workbench::IExtensionContributions doc;
    workbench::IWebviewEditor editor;
    editor.viewType = QStringLiteral("editor.scintilla");
    workbench::ContributedEditorSelector sel;
    sel.filenamePattern = QStringLiteral("*.lua");
    editor.selector.append(sel);
    editor.priority = 20;
    doc.customEditors.append(editor);
    CHECK(resolver.validate(doc, QStringLiteral("core.scintillaEditor")));
    resolver.declare(doc, QStringLiteral("core.scintillaEditor"));
    // 注册 provider（resolveEditor 要求 provider 在位且 canOpen 为真）。
    scintillaeditor::ScintillaEditorProvider resolverProvider(nullptr);
    auto registration = resolver.registerEditor(QStringLiteral("editor.scintilla"), &resolverProvider,
                                                QStringLiteral("core.scintillaEditor"));
    CHECK(registration != nullptr);
    // 先声明内置文本编辑器（priority 0）。
    workbench::IExtensionContributions builtin;
    workbench::IWebviewEditor textEditor;
    textEditor.viewType = QStringLiteral("workbench.editor.text");
    workbench::ContributedEditorSelector textSel;
    textSel.mime = QStringLiteral("text/plain");
    textEditor.selector.append(textSel);
    builtin.customEditors.append(textEditor);
    resolver.declare(builtin, QStringLiteral("core.workbench.files"));
    CHECK(resolver.resolveEditor(luaRef) == QStringLiteral("editor.scintilla"));

    std::printf("[scintilla-editor] all checks passed\n");
    return 0;
}
