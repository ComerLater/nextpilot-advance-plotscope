#include "platform/theme/common/colorUtils.h"

// 1:1 照抄 VSCode `vs/platform/theme/common/colors/editorColors.ts` 的 ColorId + 色值。
// 本仓编辑器绘制需要的行号/当前行/括号匹配语义，基准以 editor.foreground /
// editor.selectionBackground / focusBorder 表达（基准 colorRegistry 无 lineNumber/bracketMatch 独立 id），
// 故一律用基准真实存在的 ColorId，不引入自造名。

namespace nextpilot::plotscope::theme::colors {
namespace {

ColorDefaults four(const char *light, const char *dark)
{
    return ColorDefaults{ColorValue{QString::fromLatin1(light)}, ColorValue{QString::fromLatin1(dark)}, std::nullopt,
                         std::nullopt};
}

} // namespace

void registerEditorColors()
{
    // editor.background (:11) { light:#ffffff, dark:#1E1E1E }
    registerColor("editor.background", four("#ffffff", "#1E1E1E"), "Editor background color.");
    // editor.foreground (:23) { light:#333333, dark:#BBBBBB }
    registerColor("editor.foreground", four("#333333", "#BBBBBB"), "Editor default foreground color.");
    // editor.selectionBackground (:121) { light:#ADD6FF, dark:#264F78 }
    registerColor("editor.selectionBackground", four("#ADD6FF", "#264F78"), "Color of the editor selection.");
    // editorError.foreground (:70) { dark:#F14C4C, light:#E51400 }
    registerColor("editorError.foreground", four("#E51400", "#F14C4C"), "Foreground color of error squigglies.");
    // editorWarning.foreground (:83) { dark:#CCA700, light:#BF8803 }
    registerColor("editorWarning.foreground", four("#BF8803", "#CCA700"), "Foreground color of warning squigglies.");
    // editorInfo.foreground { dark:#3794FF, light:#1a85ff }
    registerColor("editorInfo.foreground", four("#1a85ff", "#3794FF"), "Foreground color of info squigglies.");
}

} // namespace nextpilot::plotscope::theme::colors
