#include "platform/theme/common/colorUtils.h"

// 1:1 照抄 VSCode `vs/workbench/common/theme.ts` 的边框类真实 ColorId + 默认色值：
//   panel.border            (:PANEL_BORDER)    { dark/light: #808080 35% 透明 }
//   editorGroup.border      (:EDITOR_GROUP_BORDER) { dark:#444444, light:#E7E7E7 }
//   tab.border              (:TAB_BORDER)      { dark:#252526, light:#F3F3F3 }
//   tab.selectedBorderTop   (:TAB_SELECTED_BORDER_TOP) { dark:focusBorder, light:focusBorder }
// 基准 hcDark/hcLight 一律是 contrastBorder，本仓无高对比 scheme，保留字段不填值。
//
// 为何落在平台的色表聚合点：ColorRegistry 只有一处注册面（colorUtils.cpp 的
// ensureBuiltinColors 聚合），对应基准 `colorRegistry.ts` 顶层 `export * from`。
// 为放这四个 token 单独新建 workbench/common 的实现库会反向拉依赖，故与其余色表同处
// colors/，文件名按基准文件（workbench/theme.ts）命名以便回查。
//
// 术语沿用基准原名：这些 id 是 VSCode 的边框语义位，不是自造名；此前 UI 借用
// tree.indentGuidesStroke（#585858，缩进参考线专用）画分隔线，导致深色下三处线条
// 亮度和语义都对不上（[W5]）。

namespace nextpilot::plotscope::theme::colors {
namespace {

ColorDefaults four(const char *light, const char *dark)
{
    return ColorDefaults{ColorValue{QString::fromLatin1(light)}, ColorValue{QString::fromLatin1(dark)}, std::nullopt,
                         std::nullopt};
}

} // namespace

void registerWorkbenchColors()
{
    // panel.border (workbench/theme.ts PANEL_BORDER) { #808080 35% -> RGBA 0x59 }
    registerColor("panel.border", four("#80808059", "#80808059"),
                  "Panel border color to separate the panel from the editor.");
    // editorGroup.border (:EDITOR_GROUP_BORDER) { dark:#444444, light:#E7E7E7 }
    registerColor("editorGroup.border", four("#E7E7E7", "#444444"),
                  "Color to separate multiple editor groups from each other.");
    // tab.border (:TAB_BORDER) { dark:#252526, light:#F3F3F3 }
    registerColor("tab.border", four("#F3F3F3", "#252526"), "Border around tabs.");
    // tab.selectedBorderTop (:TAB_SELECTED_BORDER_TOP) { dark:focusBorder, light:focusBorder }
    registerColor("tab.selectedBorderTop", four("#0090F1", "#007FD4"), "Border to the top of a selected tab.");
}

} // namespace nextpilot::plotscope::theme::colors
