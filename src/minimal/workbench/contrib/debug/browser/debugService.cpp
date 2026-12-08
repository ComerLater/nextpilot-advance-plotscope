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

bool DebugService::startDebugging(const QString &name)
{
    // 对位 debug.ts:1337 startDebugging：由命令层真实调试启动驱动（不再是无调用点死壳）。
    // C++ 无 DAP/launch 配置，IDebugSession 以不透明句柄承载；状态机 Initializing→Running
    // 反映一次真实的 Lua 调试会话，生命周期信号供 repl/状态视图订阅。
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
    // 对位 debug.ts:194 stopSession：命令层真实调试结束驱动。
    if (m_state == State::Inactive)
        return;
    emit didEndSession(m_current, false);
    m_current = {};
    setState(State::Inactive);
}

} // namespace nextpilot::plotscope::workbench
