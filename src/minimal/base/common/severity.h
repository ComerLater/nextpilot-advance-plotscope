#pragma once

#include <QString>

namespace nextpilot::plotscope::foundation {

// 对位 VSCode `Severity`（vs/base/common/severity.ts:6）：数值越大越严重，
// Ignore 表示忽略。fromValue 解析 'error'/'warning'/'warn'/'info'（不分大小写），
// 其余回落 Ignore（severity.ts:27）。
enum class Severity
{
    Ignore = 0,
    Info,
    Warning,
    Error,
};

inline Severity severityFromValue(const QString &value)
{
    if (value.isEmpty())
        return Severity::Ignore;
    if (value.compare(QStringLiteral("error"), Qt::CaseInsensitive) == 0)
        return Severity::Error;
    if (value.compare(QStringLiteral("warning"), Qt::CaseInsensitive) == 0 ||
        value.compare(QStringLiteral("warn"), Qt::CaseInsensitive) == 0)
        return Severity::Warning;
    if (value.compare(QStringLiteral("info"), Qt::CaseInsensitive) == 0)
        return Severity::Info;
    return Severity::Ignore;
}

} // namespace nextpilot::plotscope::foundation
