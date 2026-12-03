#pragma once

// 主题服务读回面（VSCode `IThemeService` 对位，位于 `vs/platform/theme/common/themeService.ts`）：
// 只收当前主题、token 取色、变更订阅，**不含切换方法**——VSCode platform 层主题接口无
// `setTheme`，切换属于 workbench 层（`IWorkbenchThemeService`）。进程级静态状态不在这里。
//
// 主题 id 沿用 VSCode `IWorkbenchTheme.id` 的口径（`light` / `dark`），不把
// `WorkbenchThemeService::Theme` 实现枚举泄漏到 common 接口。

#include <QColor>
#include "platform/instantiation/common/instantiation.h"
#include <QMetaObject>
#include <QString>

#include <functional>

namespace nextpilot::plotscope::workbench {

class IThemeService
{
public:
    virtual ~IThemeService() = default;

    // 当前主题 id。
    virtual QString currentTheme() const = 0;
    // 当前主题下的语义 token 实色；未登记 token 返回哨兵色。
    virtual QColor color(const QString &token) const = 0;
    // 主题变更订阅；返回连接用于断开（VSCode `onDidChangeTheme` 对位）。
    virtual QMetaObject::Connection onDidChangeTheme(std::function<void(const QString &themeId)> listener) = 0;
};

// 说明：本仓曾在 workbench/common/include/IThemeTokensService.h 自建一个"扩展主题
// token 读回"接口（基准 `themeService.ts` 无此类型），并入本文件后确认其服务标识
// `theme.tokens.readback` 无任何注册点、实现类缺失，是一条永远走不到的死链，已删除。
// 主题切换/扩展 token 注入一律走 VSCode 原生机制：IThemeService / IWorkbenchThemeService
// （setTheme/toggle/color/onDidChangeTheme）+ WorkbenchThemeService 的
// registerExtensionTokens/registerExtensionColors（扩展 contributes 灌入路径）。

} // namespace nextpilot::plotscope::workbench

// 服务标识（对位 VSCode 各服务文件内 Extensions 常量；去 k 前缀）。
namespace nextpilot::plotscope::workbench {
namespace Extensions {
constexpr ::nextpilot::plotscope::instantiation::ServiceIdentifier<::nextpilot::plotscope::workbench::IThemeService>
    ThemeService{"vscode.theme"};
} // namespace Extensions
} // namespace nextpilot::plotscope::workbench
