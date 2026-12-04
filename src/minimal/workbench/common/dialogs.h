#pragma once

// VSCode `workbench/common/dialogs.ts` 的 C++ 对位：DialogsModel —— 模态对话框队列 + 事件。
//
// 基准用 DeferredPromise 让 `show()` 立即返回 handle，UI 层渲染后 `item.close(result)` 兑现。
// C++ 承载差异：模态对话框天然同步，Promise<IDialogResult> → shared_ptr<DialogState> 里的同步值。
// show() 触发 onWillShow 时，已订阅的 UI handler（QtDialogHandler）在回调内同步渲染并把结果
// 经 item.close(result) 写回 state；随后触发 onDidShow。headless 无 handler 时 state 保持未关闭，
// DialogService 用安全默认结果经 handle.close() 兑现。

#include "platform/dialogs/common/dialogs.h"
#include "base/common/lifecycle.h"

#include <QList>
#include <functional>
#include <memory>
#include <utility>

namespace nextpilot::plotscope::workbench {

// 对位基准 IDialogHandle.result（Promise）+ IDialogViewItem.args，C++ 用共享状态承载同步结果。
struct DialogState
{
    dialogs::IDialogArgs args;
    dialogs::IDialogResult result;
    bool closed = false;
};
using DialogStatePtr = std::shared_ptr<DialogState>;

// 对位基准 dialogs.ts:11 IDialogViewItem。
struct IDialogViewItem
{
    dialogs::IDialogArgs args; // 对位基准 readonly args
    DialogStatePtr state;
    // 对位基准 close(result?)：兑现结果、出队、触发 onDidShow。
    std::function<void(const dialogs::IDialogResult &)> close;
};

// 对位基准 dialogs.ts:17 IDialogHandle。
struct IDialogHandle
{
    DialogStatePtr state;
    std::function<void(const dialogs::IDialogResult &)> close;

    bool isClosed() const { return state && state->closed; }
};

// 对位基准 dialogs.ts:32 DialogsModel。
class DialogsModel
{
public:
    using DialogListener = std::function<void()>;

    // 对位基准 onWillShowDialog / onDidShowDialog（Event<void> → 回调+撤销句柄）。
    std::unique_ptr<base::IDisposable> onWillShowDialog(DialogListener listener);
    std::unique_ptr<base::IDisposable> onDidShowDialog(DialogListener listener);

    // 对位基准 dialogs：当前排队/展示的对话框。
    const QList<IDialogViewItem> &dialogs() const { return m_dialogs; }

    // 对位基准 show(dialog): IDialogHandle。
    IDialogHandle show(const dialogs::IDialogArgs &args);

private:
    QList<IDialogViewItem> m_dialogs;
    QList<std::pair<quint64, DialogListener>> m_willListeners;
    QList<std::pair<quint64, DialogListener>> m_didListeners;
    quint64 m_nextToken = 1;
};

} // namespace nextpilot::plotscope::workbench
