#pragma once

// 主题服务读回面（VSCode `IThemeService` 对位，位于 `vs/platform/theme/common/themeService.ts`）：
// 只收当前主题、token 取色、变更订阅，**不含切换方法**——VSCode platform 层主题接口无
// `setTheme`，切换属于 workbench 层（`IWorkbenchThemeService`）。进程级静态状态不在这里。
//
// 主题 id 沿用 VSCode `IWorkbenchTheme.id` 的口径（`light` / `dark`），不把
// `WorkbenchThemeService::Theme` 实现枚举泄漏到 common 接口。

#include <QColor>
#include "platform/instantiation/common/instantiation.h"
#include "editor/browser/services/contribution.h" // ThemeTokenSpec（IThemeTokensService 声明面，纯数据）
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

// 扩展主题 token 读回（工作台读回面，不直连 ExtensionRegistry）。
// 本仓自建接口：基准 `themeService.ts` 无此类型；按管理员 52586169 落位表第2步
// "并入 themeService.h（已定）"归并至此，删独立文件。声明面 ThemeTokenSpec 纯数据，
// 实现由装配层提供。类名/方法签名 PascalCase 不变。
class IThemeTokensService
{
public:
    virtual ~IThemeTokensService() = default;

    // 扩展 token 全集：包 token 优先、模块 token 兜底，按 id 去重（先到者优先）、
    // 按 id 升序。
    virtual QList<nextpilot::plotscope::workbench::ThemeTokenSpec> tokens() const = 0;
};

} // namespace nextpilot::plotscope::workbench

// 服务标识（对位 VSCode 各服务文件内 Extensions 常量；去 k 前缀）。
namespace nextpilot::plotscope::workbench {
namespace Extensions {
constexpr ::nextpilot::plotscope::instantiation::ServiceIdentifier<::nextpilot::plotscope::workbench::IThemeService>
    ThemeService{"vscode.theme"};
} // namespace Extensions
} // namespace nextpilot::plotscope::workbench
