#include "platform/theme/common/theme.h"

// theme.ts 的对位物现为 header-only 枚举/纯函数（ColorScheme/ThemeTypeSelector/isDark/isHighContrast）。
// 原自造 ThemeTokens 静态色表已删除：色表机制 1:1 迁移到 ColorRegistry + colors/* + IColorTheme.getColor。
