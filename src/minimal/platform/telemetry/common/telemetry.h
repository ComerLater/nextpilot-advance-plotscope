#pragma once

// VSCode `ITelemetryService`（platform/telemetry/common/telemetry.ts）的最小对位。
//
// 只做事件采集接缝：publicLog(name, properties, measurements) + telemetryLevel 查询。
// 官方用 TelemetryLevel 枚举（Off/Crash/Error/All）而非布尔 opted-in；本接口对齐该口径。
// 默认实现不落盘、不联网（NullTelemetryService）——上报通道另卡，且必须在开启遥测后才挂接。
// 纯数据，无 QWidget，headless 可测。

#include "platform/instantiation/common/ServiceIdentifier.h"

#include <QMap>
#include <QString>

namespace nextpilot::plotscope::telemetry {

enum class TelemetryLevel
{
    Off,
    Crash,
    Error,
    All
};

struct TelemetryEvent
{
    QString name;
    QMap<QString, QString> properties;
    QMap<QString, double> measurements;
};

class ITelemetryService
{
public:
    virtual ~ITelemetryService() = default;

    virtual void publicLog(const QString &name, const QMap<QString, QString> &properties = {},
                           const QMap<QString, double> &measurements = {}) = 0;

    virtual TelemetryLevel telemetryLevel() const = 0;
};

// 默认遥测服务：纯 noop——不落盘、不联网、不缓存，publicLog 不产生任何可观测副作用。
// telemetryLevel() 恒 Off。需要真实上报时，在组合阶段注册另一个 ITelemetryService 实现替换，
// 而不是给 noop 实现挂 sink（官方亦无 setSink/events 等自定义 API）。
class NullTelemetryService final : public ITelemetryService
{
public:
    void publicLog(const QString &name, const QMap<QString, QString> &properties = {},
                   const QMap<QString, double> &measurements = {}) override;

    TelemetryLevel telemetryLevel() const override { return TelemetryLevel::Off; }
};

} // namespace nextpilot::plotscope::telemetry

namespace nextpilot::plotscope::instantiation {
template <> struct ServiceTypeTag<telemetry::ITelemetryService>
{
    static QString value() { return QStringLiteral("vscode.telemetry"); }
};
} // namespace nextpilot::plotscope::instantiation

// 服务标识（对位 VSCode 各服务文件内 Extensions 常量；去 k 前缀）。
namespace nextpilot::plotscope::workbench {
namespace Extensions {
constexpr ::nextpilot::plotscope::instantiation::ServiceIdentifier<::nextpilot::plotscope::telemetry::ITelemetryService>
    TelemetryService{"vscode.telemetry"};
} // namespace Extensions
} // namespace nextpilot::plotscope::workbench
