#pragma once

// VSCode `platform/telemetry/common/telemetryUtils.ts`：NullTelemetryServiceShape 实现（接口在 telemetry.h）。
#include "platform/telemetry/common/telemetry.h"

namespace nextpilot::plotscope::telemetry {

class NullTelemetryServiceShape final : public ITelemetryService
{
public:
    void publicLog(const QString &name, const QMap<QString, QString> &properties = {},
                   const QMap<QString, double> &measurements = {}) override;
    TelemetryLevel telemetryLevel() const override { return TelemetryLevel::Off; }
};

} // namespace nextpilot::plotscope::telemetry
