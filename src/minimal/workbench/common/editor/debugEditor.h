#pragma once

// 对位 VSCode src/vs/workbench/contrib/debug/browser/breakpointEditorContribution.ts
// 的 IDebugEditorContribution：调试器对编辑器视图的最小接缝。
//
// scripting 贡献只依赖本接口，不 include scintillaeditor（包边界：包与包不互相
// include，只经 ps_minimal 公开面协作）。编辑器 widget 实现本接口，命令层经
// qobject_cast 取当前聚焦的调试编辑器，执行期现取、不捕获裸指针。

#include <QList>
#include <QObject>
#include <QString>

namespace nextpilot::plotscope::workbench {

// 对位基准 IDebugEditorContribution.getModel()/getPosition() 的调试编辑器能力面。
// 纯 C++ 接口，配合 QObject 由实现方提供 qobject_cast 所需的元对象。
class IDebugEditor
{
public:
    virtual ~IDebugEditor() = default;

    // 编辑器当前文档源码（对位 getModel().getValue()）；Lua 调试执行它。
    virtual QByteArray debugSource() const = 0;
    // 文档显示名（调试 chunk 名与消息定位）。
    virtual QString debugName() const = 0;
    // 切换断点（行号 1 基，对齐 VSCode / Lua currentline）；line<0 表示当前光标行。
    // 返回切换后该行是否有断点。对位 editor.debug.action.toggleBreakpoint。
    virtual bool toggleBreakpoint(int line) = 0;
    // 查询某行是否有断点（1 基）。
    virtual bool hasBreakpoint(int line) const = 0;
    // 当前所有断点行（1 基，升序）。直接喂 LuaEngine.runStringDebug。
    virtual QList<int> breakpoints() const = 0;
    // 暂停行高亮（1 基；0 表示清除）。对位调试会话的 current-line decoration。
    virtual void setDebugLine(int line) = 0;
};

} // namespace nextpilot::plotscope::workbench

Q_DECLARE_INTERFACE(nextpilot::plotscope::workbench::IDebugEditor, "nextpilot.ps.IDebugEditor/1.0")
