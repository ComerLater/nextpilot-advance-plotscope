#include "ScintillaLexerFactory.h"

#include "ILexer.h"
#include "LexerModule.h"

// lexlib 的 LexerModule 工厂：Lua / Python 各自的全局模块实例。
extern const Lexilla::LexerModule lmLua;
extern const Lexilla::LexerModule lmPython;

namespace nextpilot::plotscope::scintillaeditor {

Scintilla::ILexer5 *createLexer(const QString &languageId)
{
    // languageId 来自 ILanguageService（contributes.languages / files.associations 的 id），
    // 本工厂只登记自己能造的两种语言；其余返回 nullptr（不装 lexer，按纯文本显示）。
    if (languageId == QLatin1String("lua"))
        return lmLua.Create();
    if (languageId == QLatin1String("python"))
        return lmPython.Create();
    return nullptr;
}

} // namespace nextpilot::plotscope::scintillaeditor
