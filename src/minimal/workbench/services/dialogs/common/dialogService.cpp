#include "workbench/services/dialogs/common/dialogService.h"

namespace nextpilot::plotscope::dialogs {

DialogService::DialogService() = default;
DialogService::~DialogService() = default;

bool DialogService::hasDialog() const { return !m_model.dialogs().isEmpty(); }

std::unique_ptr<base::IDisposable> DialogService::onWillShowDialog(DialogListener listener)
{
    return m_model.onWillShowDialog(std::move(listener));
}

std::unique_ptr<base::IDisposable> DialogService::onDidShowDialog(DialogListener listener)
{
    return m_model.onDidShowDialog(std::move(listener));
}

IDialogResult DialogService::safeDefault(const IDialogArgs &args) const
{
    IDialogResult result;
    switch (args.kind)
    {
        case IDialogArgs::Kind::Confirm:
        case IDialogArgs::Kind::Input:
            result.kind =
                args.kind == IDialogArgs::Kind::Input ? IDialogResult::Kind::Input : IDialogResult::Kind::Confirmation;
            // headless 安全默认：不确认（confirm=false，inputs 为空）。
            result.confirmation.confirmed = false;
            result.confirmation.hasCheckbox = args.confirmation.hasCheckbox;
            result.confirmation.checkboxChecked = false;
            result.input.confirmed = false;
            result.input.hasCheckbox = args.confirmation.hasCheckbox;
            result.input.checkboxChecked = false;
            break;
        case IDialogArgs::Kind::Prompt:
            result.kind = IDialogResult::Kind::Prompt;
            result.prompt.result = -1; // 无按钮被按（等价基准 undefined）
            result.prompt.hasCheckbox = args.prompt.hasCheckbox;
            result.prompt.checkboxChecked = false;
            break;
        case IDialogArgs::Kind::About: result.kind = IDialogResult::Kind::Confirmation; break;
    }
    return result;
}

IConfirmationResult DialogService::confirm(const IConfirmation &confirmation)
{
    IDialogArgs args;
    args.kind = IDialogArgs::Kind::Confirm;
    args.confirmation = confirmation;

    auto handle = m_model.show(args);
    if (!handle.isClosed())
        handle.close(safeDefault(args)); // headless：无 UI handler 兑现

    return handle.state->result.confirmation;
}

IPromptResult DialogService::prompt(const IPrompt &prompt)
{
    IDialogArgs args;
    args.kind = IDialogArgs::Kind::Prompt;
    args.prompt = prompt;

    auto handle = m_model.show(args);
    if (!handle.isClosed())
        handle.close(safeDefault(args));

    return handle.state->result.prompt;
}

IInputResult DialogService::input(const IInput &input)
{
    IDialogArgs args;
    args.kind = IDialogArgs::Kind::Input;
    args.input = input;

    auto handle = m_model.show(args);
    if (!handle.isClosed())
        handle.close(safeDefault(args));

    return handle.state->result.input;
}

void DialogService::about()
{
    IDialogArgs args;
    args.kind = IDialogArgs::Kind::About;

    auto handle = m_model.show(args);
    if (!handle.isClosed())
        handle.close(safeDefault(args));
}

} // namespace nextpilot::plotscope::dialogs
