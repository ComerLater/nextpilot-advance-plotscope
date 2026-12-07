#pragma once

#include "base/common/lifecycle.h"
#include "workbench/common/contributions.h"
#include "platform/instantiation/common/instantiation.h"

#include <memory>

namespace nextpilot::plotscope::workbench {
class EditorResolverService;
class IStatusbarService;
class IStatusbarEntryAccessor;
}
namespace nextpilot::plotscope::scintillaeditor {
class ScintillaEditorProvider;
}

namespace nextpilot::plotscope::scintillaeditor {

// 普通 Workbench Contribution：声明高 priority 文本 customEditor 并注册 Scintilla provider。
// src/minimal 壳零改动，靠链接后的静态登记生效。
class ScintillaEditorContribution final : public nextpilot::plotscope::workbench::IWorkbenchContribution,
                                          public nextpilot::plotscope::base::IDisposable
{
public:
    explicit ScintillaEditorContribution(const nextpilot::plotscope::instantiation::ServicesAccessor &accessor);
    ~ScintillaEditorContribution() override = default;

    void dispose() override;

private:
    nextpilot::plotscope::workbench::EditorResolverService *m_registry = nullptr;
    // 只依赖 statusbar 公开接口（VSCode IStatusbarService），不碰外壳实现类型。
    nextpilot::plotscope::workbench::IStatusbarService *m_statusbar = nullptr;
    nextpilot::plotscope::workbench::IStatusbarEntryAccessor *m_cursorEntry = nullptr;
    std::unique_ptr<ScintillaEditorProvider> m_provider;
    std::unique_ptr<nextpilot::plotscope::base::IDisposable> m_registration;
    // 编辑器动作命令（对位 VSCode editor.action.toggleWordWrap / actions.find / editor.action.startFindReplaceAction）。
    std::unique_ptr<nextpilot::plotscope::base::IDisposable> m_wordWrapCommand;
    std::unique_ptr<nextpilot::plotscope::base::IDisposable> m_findCommand;
    std::unique_ptr<nextpilot::plotscope::base::IDisposable> m_findReplaceCommand;
};

} // namespace nextpilot::plotscope::scintillaeditor
