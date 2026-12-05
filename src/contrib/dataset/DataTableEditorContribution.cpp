#include "DataTableEditorContribution.h"

#include "DataTableEditorProvider.h"
#include "editor/browser/services/contribution.h"
#include "workbench/services/editor/browser/editorResolverService.h"

#include <QDebug>

#include <memory>

namespace nextpilot::plotscope::data {

namespace {
constexpr const char *kOwner = "core.dataTable";
constexpr const char *kViewType = "workbench.editor.dataTable";
constexpr const char *kMime = "application/x-dataset-table";
} // namespace

DataTableEditorContribution::DataTableEditorContribution(
    const nextpilot::plotscope::instantiation::ServicesAccessor &accessor)
{
    using namespace nextpilot::plotscope;
    m_registry = accessor.get(workbench::Extensions::EditorResolverService);
    if (!m_registry)
        return;

    workbench::IExtensionContributions doc;
    workbench::IWebviewEditor editor;
    editor.viewType = QString::fromLatin1(kViewType);
    editor.displayName = QStringLiteral("数据表格");
    workbench::ContributedEditorSelector selector;
    selector.mime = QString::fromLatin1(kMime);
    editor.selector.append(selector);
    editor.priority = 10;
    doc.customEditors.append(editor);

    if (!m_registry->validate(doc, QString::fromLatin1(kOwner)))
        qWarning() << "[DataTableEditorContribution] customEditor 声明失败";
    else
        m_registry->declare(doc, QString::fromLatin1(kOwner));

    m_provider = std::make_unique<DataTableEditorProvider>();
    m_registration =
        m_registry->registerEditor(QString::fromLatin1(kViewType), m_provider.get(), QString::fromLatin1(kOwner));
}

DataTableEditorContribution::~DataTableEditorContribution() { dispose(); }

void DataTableEditorContribution::dispose()
{
    if (m_registration)
        m_registration->dispose();
    m_registration.reset();
    m_provider.reset();
    if (m_registry)
        m_registry->undeclare(QString::fromLatin1(kOwner));
}

} // namespace nextpilot::plotscope::data

namespace {

// 静态自注册 TU：对位 VSCode 模块副作用导入（noexcept + make_unique().release()）。
struct DataTableEditorContributionRegistrar
{
    DataTableEditorContributionRegistrar() noexcept
    {
        using namespace nextpilot::plotscope;
        workbench::registerWorkbenchContribution2(
            QStringLiteral("core.dataTable"),
            instantiation::SyncDescriptor<workbench::IWorkbenchContribution>(
                [](const instantiation::ServicesAccessor &a) {
                    return std::make_unique<data::DataTableEditorContribution>(a).release();
                }),
            workbench::LifecyclePhase::Starting);
    }
};
[[maybe_unused]] const DataTableEditorContributionRegistrar g_dataTableEditorContributionRegistered;

} // namespace
