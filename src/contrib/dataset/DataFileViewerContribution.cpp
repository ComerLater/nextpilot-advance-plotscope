#include "DataFileViewerContribution.h"

#include "DataFileViewerProvider.h"
#include "editor/browser/services/contribution.h"
#include "workbench/common/contributions.h"
#include "workbench/services/editor/browser/editorResolverService.h"

#include <QDebug>

#include <memory>

namespace nextpilot::plotscope::data {

namespace {
constexpr const char *kOwner = "core.dataFileViewer";
constexpr const char *kViewType = "workbench.editor.dataFileViewer";
} // namespace

DataFileViewerContribution::DataFileViewerContribution(
    const nextpilot::plotscope::instantiation::ServicesAccessor &accessor)
{
    using namespace nextpilot::plotscope;
    m_registry = accessor.get(workbench::Extensions::EditorResolverService);
    if (!m_registry)
        return;

    // customEditor 声明 + provider 一次注册。selector 按后缀命中数据文件：
    // 这些后缀此前无任何编辑器接管（resolveEditor 返回空），双击只得到「没有可用编辑器」。
    workbench::IWebviewEditor editor;
    editor.viewType = QString::fromLatin1(kViewType);
    editor.displayName = QStringLiteral("数据文件查看器");
    editor.owner = QString::fromLatin1(kOwner);
    for (const char *pattern : {"*.csv", "*.ulog", "*.ulg"})
    {
        workbench::ContributedEditorSelector sel;
        sel.filenamePattern = QString::fromLatin1(pattern);
        editor.selector.append(sel);
    }
    editor.priority = 5; // 低于 Scintilla(20)/Plot(10)；这几个后缀无其它声明，取到即可。

    m_provider = std::make_unique<DataFileViewerProvider>();
    m_registration = m_registry->registerEditor(editor, m_provider.get());
    if (!m_registration)
    {
        m_provider.reset();
        m_registry = nullptr;
        qWarning() << "[DataFileViewerContribution] customEditor 注册失败，跳过";
        return;
    }
    m_registered = true;
}

DataFileViewerContribution::~DataFileViewerContribution() { dispose(); }

void DataFileViewerContribution::dispose()
{
    if (!m_registered)
        return;
    m_registered = false;
    m_registration.reset();
    m_provider.reset();
    m_registry = nullptr;
}

} // namespace nextpilot::plotscope::data

namespace {

// 静态自注册 TU：对位 VSCode 模块副作用导入（noexcept + make_unique().release()）。
struct DataFileViewerContributionRegistrar
{
    DataFileViewerContributionRegistrar() noexcept
    {
        using namespace nextpilot::plotscope;
        workbench::registerWorkbenchContribution2(
            QStringLiteral("core.dataFileViewer"),
            [](const instantiation::ServicesAccessor &a) {
                return std::make_unique<data::DataFileViewerContribution>(a).release();
            },
            workbench::WorkbenchPhase::BlockStartup);
    }
};
[[maybe_unused]] const DataFileViewerContributionRegistrar g_dataFileViewerContributionRegistered;

} // namespace
