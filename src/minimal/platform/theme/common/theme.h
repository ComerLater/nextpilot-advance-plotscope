#pragma once

#include <QColor>
#include <QHash>
#include <QString>

namespace nextpilot::plotscope::theme {

// 对位 VSCode `vs/platform/theme/common/theme.ts:9` `ColorScheme`——全仓唯一的
// 亮/暗主题枚举。基准另有 HIGH_CONTRAST_DARK/HIGH_CONTRAST_LIGHT 两值，本仓无
// 高对比度色表支撑，补值即空壳（违反轮7），按"内容可裁剪"仅保留 LIGHT/DARK。
// 枚举值名 LIGHT/DARK 对齐基准（不再是自造的 Light/Dark）。
enum class ColorScheme
{
    LIGHT,
    DARK
};

// 主题 token 纯数据层：语义 token -> 双主题色值 + 系列分类色 + 可读性适配。
//
// 定位（契约 D6 / c6）：本表与纯取色函数不持有状态、不碰 QWidget / QApplication，
// 只依赖 QtGui 值类型（QColor；口径同 ps_commands 用 QKeySequence——Gui 级，
// 不是 Widgets，headless 亦可链）。主题当前态、Settings 持久化、扩展包兜底色、
// QSS / palette 生成与 theme.* 意图认领留在 workbench 层 WorkbenchThemeService。
class ThemeTokens
{
public:
    // 内置 token 色表：两套主题各一份，token 名一一对应。
    // 未知 token 返回醒目洋红 #FF00FF——缺失 token 一眼可见，不静默退化成黑/白。
    static QColor color(ColorScheme theme, const QString &token);

    // 数据系列分类色板（集中定义，不散落业务代码）；按主题做可读性适配。
    static QColor seriesColor(int index, ColorScheme theme);

    // 让同一语义色在两套背景上都可读：暗色向白提亮，亮色向黑压暗，保留色相。
    static QColor adaptColor(const QColor &c, ColorScheme theme);

    // 整套色表（供上层把 QSS 片段里的 $(token) 占位符替换成实色）。
    static const QHash<QString, QColor> &table(ColorScheme theme);
};

} // namespace nextpilot::plotscope::theme
