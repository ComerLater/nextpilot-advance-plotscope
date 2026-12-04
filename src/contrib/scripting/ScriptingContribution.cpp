#include "ScriptingContribution.h"

#include "LuaEditorProvider.h"
#include "platform/commands/common/commands.h"
#include "workbench/common/contributions.h"
#include "workbench/services/editor/browser/editorResolverService.h"

#include <QDebug>

namespace nextpilot::plotscope::script {

namespace {
constexpr const char *kScriptingOwner = "core.scripting";
constexpr const char *kLuaViewType = "script.lua";
} // namespace

ScriptingContribution::ScriptingContribution(const nextpilot::plotscope::instantiation::ServicesAccessor &accessor)
{
    auto *commands = accessor.get(nextpilot::plotscope::workbench::Extensions::CommandService);
    m_registry = accessor.get(nextpilot::plotscope::workbench::Extensions::EditorResolverService);
    if (!commands || !m_registry)
        return;

    nextpilot::plotscope::workbench::IExtensionContributions doc;
    nextpilot::plotscope::workbench::ContributedCustomEditor editor;
    editor.viewType = QString::fromLatin1(kLuaViewType);
    editor.displayName = QStringLiteral("Lua Script");
    nextpilot::plotscope::workbench::ContributedEditorSelector selector;
    selector.filenamePattern = QStringLiteral("*.lua");
    editor.selector.append(selector);
    editor.priority = 10;
    doc.customEditors.append(editor);
    // editor 声明走独立的 EditorResolverService（对位 VSCode IEditorResolverService），
    // 先 validate 再 declare，失败不留半挂载。
    if (!m_registry->validate(doc, QString::fromLatin1(kScriptingOwner)))
        qWarning() << "[ScriptingContribution] customEditor 声明失败";
    else
        m_registry->declare(doc, QString::fromLatin1(kScriptingOwner));

    m_provider = std::make_unique<LuaEditorProvider>(*commands);
    m_registration = m_registry->registerEditor(QString::fromLatin1(kLuaViewType), m_provider.get(),
                                                QString::fromLatin1(kScriptingOwner));
}

void ScriptingContribution::dispose()
{
    m_registration.reset();
    m_provider.reset();
    if (m_registry)
        m_registry->undeclare(QString::fromLatin1(kScriptingOwner));
}

} // namespace nextpilot::plotscope::script

namespace {

const bool g_scriptingContributionRegistered = []() {
    using namespace nextpilot::plotscope;
    workbench::registerWorkbenchContribution2(
        QStringLiteral("core.scripting"),
        instantiation::SyncDescriptor<workbench::IWorkbenchContribution>(
            [](const instantiation::ServicesAccessor &a) { return new script::ScriptingContribution(a); }),
        workbench::LifecyclePhase::Starting);
    return true;
}();

} // namespace
