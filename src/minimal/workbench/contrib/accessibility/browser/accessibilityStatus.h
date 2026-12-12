#pragma once

// 对位 VSCode `workbench/contrib/accessibility/browser/accessibilityStatus.ts`：
// Screen Reader Mode 状态栏项。仅当 IAccessibilityService.isScreenReaderOptimized() 为真时
// 登记：id `status.editor.screenReaderMode`、name "Screen Reader Mode"、
// text "Screen Reader Optimized"、command `showEditorScreenReaderNotification`、kind Prominent、
// RIGHT、priority 100.6（×10 → 1006）。逐字照基准 1.148.0。

#include "workbench/common/contributions.h"
#include "base/common/lifecycle.h"
#include "platform/instantiation/common/instantiation.h"

#include <memory>

namespace nextpilot::plotscope::statusbar {
class StatusBarItem;
class StatusbarService;
} // namespace nextpilot::plotscope::statusbar
namespace nextpilot::plotscope::accessibility {
class IAccessibilityService;
} // namespace nextpilot::plotscope::accessibility

namespace nextpilot::plotscope::workbench {

class AccessibilityStatusContribution final : public IWorkbenchContribution, public base::IDisposable
{
public:
    static constexpr const char *ID = "workbench.contrib.accessibilityStatus";

    explicit AccessibilityStatusContribution(const instantiation::ServicesAccessor &accessor);
    ~AccessibilityStatusContribution() override;

    void dispose() override;

private:
    void refresh();

    ::nextpilot::plotscope::statusbar::StatusbarService *m_statusbar = nullptr;
    ::nextpilot::plotscope::accessibility::IAccessibilityService *m_accessibility = nullptr;
    ::nextpilot::plotscope::statusbar::StatusBarItem *m_item = nullptr;
    std::unique_ptr<base::IDisposable> m_changeSub;
};

} // namespace nextpilot::plotscope::workbench
