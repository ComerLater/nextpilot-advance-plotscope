#include "ScintillaLexerFactory.h"

#include <cstring>

#include "ILexer.h"
#include "LexerModule.h"

// lexlib 的 LexerModule 工厂：Lua / Python 各自的全局模块实例。
extern const Lexilla::LexerModule lmLua;
extern const Lexilla::LexerModule lmPython;

namespace nextpilot::plotscope::scintillaeditor {

Scintilla::ILexer5 *createLexer(const char *languageName)
{
    if (!languageName)
        return nullptr;
    if (std::strcmp(languageName, "lua") == 0)
        return lmLua.Create();
    if (std::strcmp(languageName, "python") == 0)
        return lmPython.Create();
    return nullptr;
}

const char *languageForPath(const QString &path)
{
    if (path.endsWith(QStringLiteral(".lua"), Qt::CaseInsensitive))
        return "lua";
    if (path.endsWith(QStringLiteral(".py"), Qt::CaseInsensitive))
        return "python";
    return nullptr;
}

} // namespace nextpilot::plotscope::scintillaeditor
