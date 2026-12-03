#pragma once

// VSCode `workbench/services/dialogs/common/dialogService.ts` 的最小对位：
// headless 默认实现（接口 IDialogService 在 platform/dialogs/common/dialogs.h）。
// confirm 恒返回安全默认 false，show/info/warn/error 均 no-op；不碰 UI、不记录历史。

#include "platform/dialogs/common/dialogs.h"

namespace nextpilot::plotscope::dialogs {

class DialogService final : public IDialogService
{
public:
    bool confirm(const QString &message, const QString &title = QString()) override;
    void show(const QString &message, DialogSeverity severity, const QString &title = QString()) override;
};

} // namespace nextpilot::plotscope::dialogs
