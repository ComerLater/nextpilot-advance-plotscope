#pragma once

// 对位 VSCode `src/vs/platform/markers/common/markers.ts`：MarkerSeverity 分级契约。
// 位值 1/2/4/8 与基准 `markers.ts:62` 完全一致；compare 按严重度降序（基准 namespace
// MarkerSeverity.compare 即 b - a）。纯声明、无 Widgets/业务依赖，属 platform 层。

#include <QString>

namespace nextpilot::plotscope::markers {

// 对位 VSCode `MarkerSeverity`（markers.ts:62）。
enum class MarkerSeverity
{
    Hint = 1,
    Info = 2,
    Warning = 4,
    Error = 8,
};

// 对位基准 `MarkerSeverity.compare`（markers.ts:71）：按严重度降序。
inline int compare(MarkerSeverity a, MarkerSeverity b) { return static_cast<int>(b) - static_cast<int>(a); }

// 对位基准 `MarkerSeverity.toString`（markers.ts:80）：Error/Warning/Info/Hint 显示名。
QString toString(MarkerSeverity severity);

// 本仓适配：message level 字符串（info/warn/error/debug）→ MarkerSeverity（未识别按 Hint）。
// 基准无此函数（VSCode 消息流不带 level 字符串），属 C++ 侧适配层。
MarkerSeverity severityFromLevel(const QString &level);

} // namespace nextpilot::plotscope::markers
