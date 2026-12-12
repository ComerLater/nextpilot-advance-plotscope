#pragma once

// 对位 VSCode src/vs/editor/browser/editorBrowser.ts 的 ICodeEditor，以及
// src/vs/editor/browser/services/codeEditorService.ts 的 ICodeEditorService。
//
// 实现范围声明（同 debugService.h 骨架范式）：契约名/方法名逐字对齐基准；本仓无
// URI / ITextModel / Position / Selection 全套，以字符串 uri + int 行号承载；只实现
// 调试接入需要的方法子集，其余基准方法不注册空实现。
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

    // ---- 状态栏编辑器项的数据源与可写入面（对位 VSCode editorStatus.ts 的 6 项）----
    // 这些是带默认实现的虚函数：FakeCodeEditorService 的测试实现与无元数据编辑器走默认，
    // 真实 ScintillaEditorWidget 覆写以承载/切换状态。默认文案与 ITextModel 兜底一致。
    // selection → workbench.action.gotoLine
    virtual QString encoding() const { return QStringLiteral("UTF-8"); }
    virtual QString eol() const { return QStringLiteral("\n"); }
    virtual QString languageId() const { return {}; }
    virtual int tabSize() const { return 4; }
    virtual bool insertSpaces() const { return true; }

    // 变更入口（对位基准 textModel.setEncoding / pushEOL / setLanguageId / updateOptions）：
    // 默认实现只更新可写状态允许的字段（无编辑器时静默），真实实现落到文档/视图。
    virtual void setEncoding(const QString &) {}
    virtual void setEol(const QString &) {}
    virtual void setLanguageId(const QString &) {}
    virtual void setIndentation(int, bool) {}
    // gotoLine：把光标移到 1 基行号（对位 revealLine）。默认无操作。
    virtual void revealLine(int) {}
    // 对位 ICodeEditor.revealPosition(position)：行列定位（1 基）。
    // 默认退化为只跳行——不支持列的编辑器不会因此失效（对位基准的 revealPosition 允许列忽略）。
    virtual void revealPosition(int lineNumber, int column)
    {
        (void)column;
        revealLine(lineNumber);
    }

    // 对位 ICodeEditor.trigger(source, handlerId, payload)（editorBrowser.ts:736）：
    // 按内建命令 id 派发编辑器动作，编辑器命令作用对象就是它，不再按控件类型 qobject_cast。
    // 本仓无 handler 注册表，只映射基准内建命令 id；未识别 id 静默无操作。
    virtual void trigger(const QString &source, const QString &handlerId)
    {
        (void)source;
        (void)handlerId;
    }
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
