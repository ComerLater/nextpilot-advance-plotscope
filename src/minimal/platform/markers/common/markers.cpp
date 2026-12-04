#include "markers/common/markers.h"

namespace nextpilot::plotscope::markers {

QString toString(MarkerSeverity severity)
{
    switch (severity)
    {
        case MarkerSeverity::Error: return QStringLiteral("Error");
        case MarkerSeverity::Warning: return QStringLiteral("Warning");
        case MarkerSeverity::Info: return QStringLiteral("Info");
        case MarkerSeverity::Hint:
        default: return QStringLiteral("Hint");
    }
}

MarkerSeverity severityFromLevel(const QString &level)
{
    if (level == QStringLiteral("error"))
        return MarkerSeverity::Error;
    if (level == QStringLiteral("warn"))
        return MarkerSeverity::Warning;
    if (level == QStringLiteral("info"))
        return MarkerSeverity::Info;
    if (level == QStringLiteral("debug"))
        return MarkerSeverity::Hint;
    return MarkerSeverity::Hint;
}

} // namespace nextpilot::plotscope::markers
