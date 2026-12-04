#include "debugService.h"

namespace nextpilot::plotscope::workbench {

DebugService &DebugService::instance()
{
    static DebugService self;
    return self;
}

void DebugService::setState(State state)
{
    if (m_state == state)
        return;
    m_state = state;
    emit didChangeState(state);
}

bool DebugService::startSession(const QString &name)
{
    // 骨架：当前无 DAP 后端，不建立真实会话。仅设置 Initializing→Running 状态并发出
    // 生命周期信号，供 repl/状态视图订阅。lua 调试器接入后在此创建 IDebugSession 并连 DAP。
    if (m_state != State::Inactive)
        return false;
    setState(State::Initializing);
    IDebugSession session;
    session.id = QStringLiteral("debug.session.1");
    session.name = name;
    emit willNewSession(session);
    m_current = session;
    emit didNewSession(session);
    setState(State::Running);
    return true;
}

void DebugService::stopSession()
{
    if (m_state == State::Inactive)
        return;
    emit didEndSession(m_current, false);
    m_current = {};
    setState(State::Inactive);
}

} // namespace nextpilot::plotscope::workbench
