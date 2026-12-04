#include "workbench/common/dialogs.h"

namespace nextpilot::plotscope::workbench {

std::unique_ptr<base::IDisposable> DialogsModel::onWillShowDialog(DialogListener listener)
{
    if (!listener)
        return nullptr;
    const quint64 token = m_nextToken++;
    m_willListeners.append({token, std::move(listener)});
    auto *listeners = &m_willListeners;
    return base::toDisposable([listeners, token]() {
        for (int i = 0; i < listeners->size(); ++i)
            if (listeners->at(i).first == token)
            {
                listeners->removeAt(i);
                break;
            }
    });
}

std::unique_ptr<base::IDisposable> DialogsModel::onDidShowDialog(DialogListener listener)
{
    if (!listener)
        return nullptr;
    const quint64 token = m_nextToken++;
    m_didListeners.append({token, std::move(listener)});
    auto *listeners = &m_didListeners;
    return base::toDisposable([listeners, token]() {
        for (int i = 0; i < listeners->size(); ++i)
            if (listeners->at(i).first == token)
            {
                listeners->removeAt(i);
                break;
            }
    });
}

IDialogHandle DialogsModel::show(const dialogs::IDialogArgs &args)
{
    auto state = std::make_shared<DialogState>();
    state->args = args;

    // close：写结果、标记关闭、出队、触发 onDidShow（对位基准 IDialogViewItem.close）。
    auto close = [this, state](const dialogs::IDialogResult &result) {
        if (state->closed)
            return;
        state->result = result;
        state->closed = true;
        for (int i = 0; i < m_dialogs.size(); ++i)
            if (m_dialogs.at(i).state == state)
            {
                m_dialogs.removeAt(i);
                break;
            }
        const auto listeners = m_didListeners; // 快照，防回调内增删
        for (const auto &entry : listeners)
            if (entry.second)
                entry.second();
    };

    IDialogViewItem item;
    item.args = args;
    item.state = state;
    item.close = close;
    m_dialogs.append(item);

    const auto willListeners = m_willListeners; // 快照
    for (const auto &entry : willListeners)
        if (entry.second)
            entry.second();

    return IDialogHandle{state, close};
}

} // namespace nextpilot::plotscope::workbench
