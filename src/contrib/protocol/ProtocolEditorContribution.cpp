#include "ProtocolEditorContribution.h"

#include "ProtocolEditorProvider.h"
#include "platform/theme/common/themeService.h"
#include "workbench/common/contributions.h"
#include "workbench/services/editor/browser/editorResolverService.h"

#include <QDebug>

namespace nextpilot::plotscope::protocol {

namespace {
constexpr const char *kOwner = "core.protocol";
constexpr const char *kViewType = "workbench.editor.protocol";
constexpr const char *kFilenamePattern = "*.psproto";
} // namespace

ProtocolEditorContribution::ProtocolEditorContribution(
    const nextpilot::plotscope::instantiation::ServicesAccessor &accessor)
{
    using namespace nextpilot::plotscope;
    m_registry = accessor.get(workbench::Extensions::EditorResolverService);
    auto *theme = accessor.get(workbench::Extensions::ThemeService);
    if (!m_registry)
        return;

    workbench::IExtensionContributions doc;
    workbench::IWebviewEditor editor;
    editor.viewType = QString::fromLatin1(kViewType);
    editor.displayName = QStringLiteral("Protocol");
    workbench::ContributedEditorSelector selector;
    selector.filenamePattern = QString::fromLatin1(kFilenamePattern);
    editor.selector.append(selector);
    editor.priority = 10;
    doc.customEditors.append(editor);

    if (!m_registry->validate(doc, QString::fromLatin1(kOwner)))
        qWarning() << "[ProtocolEditorContribution] customEditor 声明失败";
    else
        m_registry->declare(doc, QString::fromLatin1(kOwner));

    m_provider = std::make_unique<ProtocolEditorProvider>(theme);
    m_registration =
        m_registry->registerEditor(QString::fromLatin1(kViewType), m_provider.get(), QString::fromLatin1(kOwner));
}

void ProtocolEditorContribution::dispose()
{
    if (m_registration)
        m_registration->dispose();
    m_registration.reset();
    m_provider.reset();
    if (m_registry)
        m_registry->undeclare(QString::fromLatin1(kOwner));
}

} // namespace nextpilot::plotscope::protocol

namespace {

const bool g_protocolPageContributionRegistered = []() {
    using namespace nextpilot::plotscope;
    workbench::registerWorkbenchContribution2(
        QStringLiteral("core.protocol"),
        instantiation::SyncDescriptor<workbench::IWorkbenchContribution>(
            [](const instantiation::ServicesAccessor &a) { return new protocol::ProtocolEditorContribution(a); }),
        workbench::LifecyclePhase::Starting);
    return true;
}();

} // namespace
