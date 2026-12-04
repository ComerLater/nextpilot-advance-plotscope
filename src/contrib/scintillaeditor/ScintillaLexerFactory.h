#pragma once

#include <QString>

// 把 vendored Lexilla 的 Lua / Python lexer 包成 Scintilla ILexer5 工厂。
// 不编 Lexilla 上游 src/Lexilla.cxx（它静态引用全部 lexer），这里只接本产品需要的两种。

namespace Scintilla {
class ILexer5;
}

namespace nextpilot::plotscope::scintillaeditor {

// 返回新分配的 ILexer5*，由 Scintilla 经 SCI_SETILEXER 接管所有权；未知语言返回 nullptr。
Scintilla::ILexer5 *createLexer(const char *languageName);

// 按资源路径推断语言名（"lua" / "python"），无匹配返回 nullptr。
const char *languageForPath(const QString &path);

} // namespace nextpilot::plotscope::scintillaeditor
