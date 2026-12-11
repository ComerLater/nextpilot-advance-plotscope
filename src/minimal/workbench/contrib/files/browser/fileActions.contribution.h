#pragma once

// fileActions.contribution.h —— 对位 VSCode
// workbench/contrib/files/browser/fileActions.contribution.ts。
// 把 explorer/context 与 editor/title/context 标准菜单项注册到 MenuRegistry，
// 并把对应命令 handler 注册到 CommandsRegistry；路径经 context key 传递。

#include "base/common/lifecycle.h"
#include "platform/instantiation/common/instantiation.h"
#include "workbench/common/contributions.h" // IWorkbenchContribution

#include <memory>
#include <vector>

namespace nextpilot::plotscope::commands {
class ContextKeyService;
class CommandsRegistry;
} // namespace nextpilot::plotscope::commands

namespace nextpilot::plotscope::dialogs {
class IDialogService;
} // namespace nextpilot::plotscope::dialogs

namespace nextpilot::plotscope::workbench {
class IEditorService;
class IWorkbenchContribution;
class MenuRegistry;
} // namespace nextpilot::plotscope::workbench

namespace nextpilot::plotscope::workbench::files {

// 对位基准 FileActionsContribution：注册文件树/编辑器页签上下文菜单命令与菜单项。
class FileActionsContribution final : public IWorkbenchContribution
{
public:
    explicit FileActionsContribution(const nextpilot::plotscope::instantiation::ServicesAccessor &accessor);
    ~FileActionsContribution() { dispose(); }
    void dispose();

private:
    void registerCommands();
    void registerMenus();
    void registerEditorCommands();     // EditorContext 编辑区命令（clipboard.ts / editorExtensions.ts）
    void registerEditorContextMenus(); // EditorContext 菜单项
    void reg(std::unique_ptr<base::IDisposable> d);
    QString currentParent() const;
    void openFocused() const;

    commands::ContextKeyService *m_contextKeys = nullptr;
    commands::CommandsRegistry *m_commands = nullptr;
    MenuRegistry *m_menus = nullptr;
    IEditorService *m_editorService = nullptr;
    dialogs::IDialogService *m_dialogService = nullptr;
    std::vector<std::unique_ptr<base::IDisposable>> m_registrations;
};

} // namespace nextpilot::plotscope::workbench::files
