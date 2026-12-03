#include "workbench/services/dialogs/common/dialogService.h"

namespace nextpilot::plotscope::dialogs {

bool DialogService::confirm(const QString &, const QString &) { return false; }

void DialogService::show(const QString &, Severity, const QString &) {}

} // namespace nextpilot::plotscope::dialogs
