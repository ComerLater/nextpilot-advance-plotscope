#include "PlotEditorContribution.h"

#include "PlotEditorProvider.h"
#include "platform/theme/common/themeService.h"
#include "workbench/common/contributions.h"
#include "workbench/services/editor/browser/editorResolverService.h"

#include <QDebug>

namespace nextpilot::plotscope::plot {

namespace {
constexpr const char *kOwner = "core.plot";
constexpr const char *kViewType = "workbench.editor.plot";
constexpr const char *kFilenamePattern = "*.psplot";
} // namespace

PlotEditorContribution::PlotEditorContribution(const nextpilot::plotscope::instantiation::ServicesAccessor &accessor)
{
    using namespace nextpilot::plotscope;
    m_registry = accessor.get(workbench::Extensions::EditorResolverService);
    auto *theme = accessor.get(workbench::Extensions::ThemeService);
    if (!m_registry)
        return;

    workbench::IExtensionContributions doc;
    workbench::IWebviewEditor editor;
    editor.viewType = QString::fromLatin1(kViewType);
    editor.displayName = QStringLiteral("Plot");
    workbench::ContributedEditorSelector selector;
    selector.filenamePattern = QString::fromLatin1(kFilenamePattern);
    editor.selector.append(selector);
    editor.priority = 10;
    doc.customEditors.append(editor);

    if (!m_registry->validate(doc, QString::fromLatin1(kOwner)))
        qWarning() << "[PlotEditorContribution] customEditor 声明失败";
    else
        m_registry->declare(doc, QString::fromLatin1(kOwner));

    m_provider = std::make_unique<PlotEditorProvider>(theme);
    m_registration =
        m_registry->registerEditor(QString::fromLatin1(kViewType), m_provider.get(), QString::fromLatin1(kOwner));
}

void PlotEditorContribution::dispose()
{
    if (m_registration)
        m_registration->dispose();
    m_registration.reset();
    m_provider.reset();
    if (m_registry)
        m_registry->undeclare(QString::fromLatin1(kOwner));
}

} // namespace nextpilot::plotscope::plot

namespace {

const bool g_plotPageContributionRegistered = []() {
    using namespace nextpilot::plotscope;
    workbench::registerWorkbenchContribution2(
        QStringLiteral("core.plot"),
        instantiation::SyncDescriptor<workbench::IWorkbenchContribution>(
            [](const instantiation::ServicesAccessor &a) { return new plot::PlotEditorContribution(a); }),
        workbench::LifecyclePhase::Starting);
    return true;
}();

} // namespace
