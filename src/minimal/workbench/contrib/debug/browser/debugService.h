#pragma once

// 契约对位 VSCode workbench/contrib/debug/common/debug.ts（State / getStateLabel /
// IDebugService / IDebugSession）；文件名与落位对位 browser/debugService.ts。
// C++ 合并单文件承载契约+实现（基准拆在两个 .ts）。
//
// 骨架范围（用户裁定 C10：后续 lua 编辑器需要调试，先立契约骨架，
// 注释标明当前实现范围——同 AbstractStorageService 范式）：
//   - 契约名、枚举值、核心方法名 1:1 对齐基准；
//   - 当前工作台只有 repl 调试控制台事件视图（contrib/debug/browser/repl.*），
//     无 DAP 会话/断点/调用栈引擎——状态恒 Inactive；
//   - DAP 全套方法（focusStackFrame/addBreakpoints/watch 等）待 lua 调试器接入后补，
//     本骨架不注册空实现（避免死代码）；
//   - 基准 Promise → 同步承载，Event → Qt 信号，IDebugSession → 不透明句柄（语言差异）。

#include <QObject>
#include <QString>

namespace nextpilot::plotscope::workbench {

// 对位基准 debug.ts:217 State（四值，顺序一致）。
enum class State
{
    Inactive = 0,
    Initializing = 1,
    Stopped = 2,
    Running = 3
};

// 对位基准 debug.ts:224 getStateLabel。
inline QString getStateLabel(State state)
{
    switch (state)
    {
        case State::Initializing: return QStringLiteral("initializing");
        case State::Stopped: return QStringLiteral("stopped");
        case State::Running: return QStringLiteral("running");
        default: return QStringLiteral("inactive");
    }
}

// 对位基准 IDebugSession（不透明会话句柄，C++ 侧只承载 id + 名称）。
struct IDebugSession
{
    QString id;
    QString name;
};

// 对位基准 IDebugService（debug.ts:1154）。C++ 承载：进程级单例 instance()
// （同 markerService 惯例），Event → Qt 信号，Promise → 同步返回。
class DebugService : public QObject
{
    Q_OBJECT
public:
    static DebugService &instance();

    // 对位基准 IDebugService.state：当前无会话，恒 Inactive。
    State state() const { return m_state; }

    // 对位基准 IDebugService 会话入口骨架：当前无 DAP 后端，start 不建立真实会话，
    // 仅切换状态并发出生命周期信号，供 repl/状态视图订阅；lua 调试器接入后替换为真实会话。
    bool startSession(const QString &name);
    void stopSession();

Q_SIGNALS:
    // 对位基准 onDidChangeState: Event<State>。
    void didChangeState(State state);
    // 对位基准 onWillNewSession / onDidNewSession: Event<IDebugSession>。
    void willNewSession(const IDebugSession &session);
    void didNewSession(const IDebugSession &session);
    // 对位基准 onDidEndSession: Event<{session, restart}>。
    void didEndSession(const IDebugSession &session, bool restart);

private:
    DebugService() = default;
    void setState(State state);

    State m_state = State::Inactive;
    IDebugSession m_current;
};

} // namespace nextpilot::plotscope::workbench
