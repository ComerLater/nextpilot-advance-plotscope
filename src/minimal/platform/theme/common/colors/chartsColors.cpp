#include "platform/theme/common/colorUtils.h"

// 1:1 照抄 VSCode `vs/platform/theme/common/colors/chartsColors.ts`：
// 8 个 charts.* ColorId + 色值。基准用引用 defaults（charts.red=editorErrorForeground 等），
// 本仓以展开后的等效色值承载（行为一致）：
//   charts.foreground = foreground {dark:#CCCCCC, light:#616161}
//   charts.lines      = transparent(foreground,.5)
//   charts.red        = editorErrorForeground   {dark:#F14C4C, light:#E51400}
//   charts.blue       = editorInfoForeground    {dark:#3794FF, light:#1a85ff}
//   charts.yellow     = editorWarningForeground {dark:#CCA700, light:#BF8803}

namespace nextpilot::plotscope::theme::colors {
namespace {

ColorDefaults four(const char *light, const char *dark)
{
    return ColorDefaults{ColorValue{QString::fromLatin1(light)}, ColorValue{QString::fromLatin1(dark)}, std::nullopt,
                         std::nullopt};
}

} // namespace

void registerChartsColors()
{
    // charts.foreground (:13) = foreground
    registerColor("charts.foreground", four("#616161", "#CCCCCC"), "The foreground color used in charts.");
    // charts.lines (:17) = transparent(foreground,.5) -> 半透明前景
    registerColor("charts.lines", four("#61616180", "#CCCCCC80"), "The color used for horizontal lines in charts.");
    // charts.red (:21) = editorErrorForeground
    registerColor("charts.red", four("#E51400", "#F14C4C"), "The red color used in chart visualizations.");
    // charts.blue (:25) = editorInfoForeground
    registerColor("charts.blue", four("#1a85ff", "#3794FF"), "The blue color used in chart visualizations.");
    // charts.yellow (:29) = editorWarningForeground
    registerColor("charts.yellow", four("#BF8803", "#CCA700"), "The yellow color used in chart visualizations.");
    // charts.orange (:33) { dark:#D18616, light:#D18616 }
    registerColor("charts.orange", four("#D18616", "#D18616"), "The orange color used in chart visualizations.");
    // charts.green (:37) { dark:#89D185, light:#388A34 }
    registerColor("charts.green", four("#388A34", "#89D185"), "The green color used in chart visualizations.");
    // charts.purple (:41) { dark:#B180D7, light:#652D90 }
    registerColor("charts.purple", four("#652D90", "#B180D7"), "The purple color used in chart visualizations.");
}

} // namespace nextpilot::plotscope::theme::colors
