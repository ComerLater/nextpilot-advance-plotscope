#pragma once

// VSCode `IDialogService`（platform/dialogs/common/dialogs.ts）的最小对位。
// 基准把接口（IDialogService）与 decorator 放在同一文件；本仓按 C++ 头源分离，
// 接口在此；headless 默认实现 DialogService 在 workbench/services/dialogs/common/dialogService.h（基准分两文件）。
//
// 请求-响应接缝：platform 层只定义"要问什么、拿回什么"，不含任何 QWidget。
// 默认实现是 headless 的（confirm 返回安全默认 false，其余 no-op），保证 core /
// headless 不引入 Widgets；UI 层可在组合阶段注入真实处理器替换默认行为。
//
// 非对位项（留单独卡）：官方 IDialogService.confirm 返回 Promise<IConfirmationResult>，
// 这里是同步 bool、且会话/入参结构与官方 IConfirmation 不同。当前 minimal 无真实弹窗，
// 故保留同步 headless 契约；接真实 UI 或二次开发插件前需单独改造为异步对位。

#include "platform/instantiation/common/instantiation.h"
#include "base/common/severity.h"

#include <QString>

namespace nextpilot::plotscope::dialogs {

// 对位基准 dialogs.ts 直接用 Severity（从 base/common/severity import）；本仓 Severity 归 foundation 命名空间。
using foundation::Severity;

class IDialogService
{
public:
    virtual ~IDialogService() = default;

    // 是/否确认。返回 true = 用户确认；headless 默认实现返回 false。
    virtual bool confirm(const QString &message, const QString &title = QString()) = 0;

    // 单向提示（无返回值）。
    virtual void show(const QString &message, Severity severity, const QString &title = QString()) = 0;

    void info(const QString &message, const QString &title = QString()) { show(message, Severity::Info, title); }
    void warn(const QString &message, const QString &title = QString()) { show(message, Severity::Warning, title); }
    void error(const QString &message, const QString &title = QString()) { show(message, Severity::Error, title); }
};

} // namespace nextpilot::plotscope::dialogs

namespace nextpilot::plotscope::instantiation {
template <> struct ServiceTypeTag<dialogs::IDialogService>
{
    static QString value() { return QStringLiteral("dialogService"); }
};
} // namespace nextpilot::plotscope::instantiation

// 服务标识（对位 VSCode 各服务文件内 Extensions 常量；去 k 前缀）。
namespace nextpilot::plotscope::workbench {
namespace Extensions {
constexpr ::nextpilot::plotscope::instantiation::ServiceIdentifier<::nextpilot::plotscope::dialogs::IDialogService>
    DialogService{"dialogService"};
} // namespace Extensions
} // namespace nextpilot::plotscope::workbench
