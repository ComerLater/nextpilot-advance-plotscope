#pragma once

// 1:1 照抄 VSCode `vs/platform/theme/common/theme.ts`：
// ColorScheme / ThemeTypeSelector / isHighContrast / isDark。
//
// ColorScheme 枚举值名与基准完全一致。基准另有 HIGH_CONTRAST_DARK/HIGH_CONTRAST_LIGHT 两值，
// 本仓无高对比色表支撑，补值即空壳（违反"无空壳"原则），按"内容可裁剪"仅保留 LIGHT/DARK；
// 这是唯一裁剪，其余契约与基准逐字符对位。

namespace nextpilot::plotscope::theme {

// 对位 theme.ts:9 `export enum ColorScheme`（顺序按基准 DARK 在前）。
enum class ColorScheme
{
    DARK,
    LIGHT
};

// 对位 theme.ts:15 `export enum ThemeTypeSelector`。
enum class ThemeTypeSelector
{
    VS,
    VS_DARK,
    HC_BLACK,
    HC_LIGHT
};

// 对位 theme.ts:23 `isHighContrast`。本仓无高对比值，恒 false（裁剪语义）。
constexpr bool isHighContrast(ColorScheme scheme)
{
    (void)scheme;
    return false;
}

// 对位 theme.ts:27 `isDark`。
constexpr bool isDark(ColorScheme scheme) { return scheme == ColorScheme::DARK; }

} // namespace nextpilot::plotscope::theme
