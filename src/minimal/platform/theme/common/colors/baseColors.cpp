#include "platform/theme/common/colorUtils.h"

// 1:1 照抄 VSCode `vs/platform/theme/common/colors/baseColors.ts`：
// ColorId 名、色值、registerColor 调用与基准逐条对位。hcDark/hcLight 基准有值但本仓
// ColorScheme 无高对比（内容可裁剪），保留字段不填值。
//
// 基准 `transparent(foreground, .7)` / `Color.white` 等派生值在 C++ 以
// 展开后的等效色值承载（QColor + alpha），行为一致。

namespace nextpilot::plotscope::theme::colors {
namespace {

ColorDefaults four(const char *light, const char *dark)
{
    return ColorDefaults{ColorValue{QString::fromLatin1(light)}, ColorValue{QString::fromLatin1(dark)}, std::nullopt,
                         std::nullopt};
}

} // namespace

void registerBaseColors()
{
    // foreground (baseColors.ts:13) { dark:#CCCCCC, light:#616161, hcDark:#FFFFFF, hcLight:#292929 }
    registerColor("foreground", four("#616161", "#CCCCCC"), "Overall foreground color.");
    // disabledForeground (:21) { dark:#CCCCCC80, light:#61616180 }
    registerColor("disabledForeground", four("#61616180", "#CCCCCC80"), "Overall foreground for disabled elements.");
    // errorForeground (:25) { dark:#F48771, light:#A1260D }
    registerColor("errorForeground", four("#A1260D", "#F48771"), "Overall foreground color for error messages.");
    // descriptionForeground (:29) { light:#717171, dark:transparent(foreground,0.7)≈#CCCCCCB3 }
    registerColor("descriptionForeground", four("#717171", "#CCCCCCB3"), "Foreground color for description text.");
    // focusBorder (:37) { dark:#007FD4, light:#0090F1 }
    registerColor("focusBorder", four("#0090F1", "#007FD4"), "Overall border color for focused elements.");
    // contrastBorder (:41) { light:null, dark:null } -> 无对位实色，空表项
    registerColor("contrastBorder", ColorDefaults{}, "An extra border around elements for contrast.");
    // selection.background (:49) null defaults -> 空表项
    registerColor("selection.background", ColorDefaults{}, "The background color of text selections.");
}

} // namespace nextpilot::plotscope::theme::colors
