#include "platform/telemetry/common/telemetryUtils.h"

namespace nextpilot::plotscope::telemetry {

void NullTelemetryServiceShape::publicLog(const QString &, const QMap<QString, QString> &,
                                          const QMap<QString, double> &)
{
}

} // namespace nextpilot::plotscope::telemetry
