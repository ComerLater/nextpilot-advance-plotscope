#pragma once

// 对位 VSCode src/vs/editor/browser/editorBrowser.ts 的 ICodeEditor，以及
// src/vs/editor/browser/services/codeEditorService.ts 的 ICodeEditorService。
//
// 实现范围声明（同 debugService.h 骨架范式）：契约名/方法名逐字对齐基准；本仓无
// URI / ITextModel / Position / Selection 全套，以字符串 uri + int 行号承载；只实现
// IL0JGB 调试需要的方法子集，其余基准方法不注册空实现。
//   ICodeEditor.hasModel()                 → editorBrowser.ts:1272
//   ICodeEditor.getModel().uri             → editorBrowser.ts:890（本仓 modelUri()）
//   ICodeEditor.getModel().getValue()      → 本仓 modelValue()（QByteArray）
//   ICodeEditor.getPosition().lineNumber   → editorBrowser.ts:1290（本仓 currentLine()）
//   ICodeEditor.getSelections()            → editorBrowser.ts:1300（本仓 selectedLines()）
//   ICodeEditorService.getFocusedCodeEditor / getActiveCodeEditor → codeEditorService.ts:44/59

#include "platform/instantiation/common/instantiation.h"

#include <QByteArray>
#include <QList>
#include <QString>

namespace nextpilot::plotscope::workbench {

// 对位 ICodeEditor：编辑器视图契约（qobject_cast 取实现，实现方为 QObject）。
class ICodeEditor
{
public:
    virtual ~ICodeEditor() = default;

    // 对位 ICodeEditor.hasModel()：编辑器是否已绑定文档模型。
    virtual bool hasModel() const = 0;
    // 对位 ICodeEditor.getModel().uri：文档资源标识（本仓为文件路径）。
    virtual QString modelUri() const = 0;
    // 对位 ICodeEditor.getModel().getValue()：文档当前源码。
    virtual QByteArray modelValue() const = 0;
    // 对位 ICodeEditor.getPosition().lineNumber：光标所在行（1 基）。
    virtual int currentLine() const = 0;
    // 对位 ICodeEditor.getSelections() 各 selection 的 position.lineNumber（1 基）。
    virtual QList<int> selectedLines() const = 0;
};

// 对位 ICodeEditorService：取聚焦/激活的代码编辑器（视图层，区别于文件级 IEditorService）。
class ICodeEditorService
{
public:
    virtual ~ICodeEditorService() = default;

    // 对位 getFocusedCodeEditor()：当前键盘聚焦的代码编辑器。
    virtual ICodeEditor *getFocusedCodeEditor() const = 0;
    // 对位 getActiveCodeEditor()：当前激活组的代码编辑器（无聚焦时回退）。
    virtual ICodeEditor *getActiveCodeEditor() const = 0;
};

} // namespace nextpilot::plotscope::workbench

#include <QObject>
Q_DECLARE_INTERFACE(nextpilot::plotscope::workbench::ICodeEditor, "nextpilot.ps.ICodeEditor/1.0")

namespace nextpilot::plotscope::workbench {
namespace Extensions {
// 对位 VSCode codeEditorService.ts 中 ICodeEditorService 的服务标识。
constexpr ::nextpilot::plotscope::instantiation::ServiceIdentifier<ICodeEditorService> CodeEditorService{
    "codeEditorService"};
} // namespace Extensions
} // namespace nextpilot::plotscope::workbench
