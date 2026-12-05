#include "debugModel.h"

#include <algorithm>

namespace nextpilot::plotscope::workbench {

DebugModel::DebugModel(QObject *parent) : QObject(parent) {}

QVector<Breakpoint> DebugModel::getBreakpoints(const BreakpointsFilter &filter) const
{
    QVector<Breakpoint> out;
    for (const Breakpoint &bp : m_breakpoints)
    {
        if (!filter.uri.isEmpty() && bp.uri != filter.uri)
            continue;
        if (filter.lineNumber != 0 && bp.lineNumber != filter.lineNumber)
            continue;
        out.append(bp);
    }
    std::sort(out.begin(), out.end(), [](const Breakpoint &a, const Breakpoint &b) {
        if (a.uri != b.uri)
            return a.uri < b.uri;
        return a.lineNumber < b.lineNumber;
    });
    return out;
}

QVector<Breakpoint> DebugModel::addBreakpoints(const QString &uri, const QVector<int> &lineNumbers)
{
    QVector<Breakpoint> result;
    bool changed = false;
    for (int line : lineNumbers)
    {
        if (line < 1)
            continue;
        auto it = std::find_if(m_breakpoints.begin(), m_breakpoints.end(),
                               [&](const Breakpoint &bp) { return bp.uri == uri && bp.lineNumber == line; });
        if (it != m_breakpoints.end())
        {
            result.append(*it);
            continue;
        }
        Breakpoint bp;
        bp.id = QStringLiteral("bp:%1:%2").arg(m_nextId++).arg(line);
        bp.uri = uri;
        bp.lineNumber = line;
        m_breakpoints.append(bp);
        result.append(bp);
        changed = true;
    }
    if (changed)
        Q_EMIT didChangeBreakpoints();
    return result;
}

int DebugModel::debugLine(const QString &uri) const { return m_debugLines.value(uri, 0); }

void DebugModel::setDebugLine(const QString &uri, int line)
{
    if (line <= 0)
        m_debugLines.remove(uri);
    else
        m_debugLines.insert(uri, line);
    Q_EMIT didChangeDebugLine();
}

void DebugModel::removeBreakpoints(const QString &id)
{
    const int before = m_breakpoints.size();
    m_breakpoints.erase(
        std::remove_if(m_breakpoints.begin(), m_breakpoints.end(), [&](const Breakpoint &bp) { return bp.id == id; }),
        m_breakpoints.end());
    if (m_breakpoints.size() != before)
        Q_EMIT didChangeBreakpoints();
}

} // namespace nextpilot::plotscope::workbench
