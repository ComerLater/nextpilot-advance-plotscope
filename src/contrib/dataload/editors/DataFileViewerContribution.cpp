#include "DataFileViewerContribution.h"

#include "DataFileViewerProvider.h"
#include "workbench/services/editor/browser/editorResolverService.h"

#include <QDebug>

#include <memory>

namespace nextpilot::plotscope::data {

namespace {
constexpr const char *kOwner = "core.dataFileViewer";
constexpr const char *kViewType = "workbench.editor.dataFileViewer";

// 声明面必须与真实能力一致：只声明产品里真能解析的后缀。
// ulog/ulg 的解析器（ps_toolbox_autopilot）还没链进 plotscope 目标，链进来之后再补声明。
const QStringList &filenamePatterns()
{
    static const QStringList kPatterns{QStringLiteral("*.csv")};
    return kPatterns;
}
} // namespace

DataFileViewerContribution::DataFileViewerContribution(
    const nextpilot::plotscope::instantiation::ServicesAccessor &accessor)
{
    using namespace nextpilot::plotscope;
    m_registry = accessor.get(workbench::Extensions::EditorResolverService);
    if (!m_registry)
        return;

    workbench::IWebviewEditor editor;
    editor.viewType = QString::fromLatin1(kViewType);
    editor.displayName = QStringLiteral("数据文件");
    editor.owner = QString::fromLatin1(kOwner);
    for (const QString &pattern : filenamePatterns())
    {
        workbench::ContributedEditorSelector selector;
        selector.filenamePattern = pattern;
        editor.selector.append(selector);
    }
    // 对位 contributes.customEditors.priority = "option"：
    // 默认仍由文本编辑器打开 csv，用户经 `Reopen Editor With...` 选中本查看器
    // （选择写进 workbench.editorAssociations）后才由它接管。
    editor.priority = workbench::EditorPriority::Option;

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
    // IDisposable 析构不触发撤销 lambda：显式 dispose() 再 reset()，精确撤销声明 + provider。
    if (m_registration)
        m_registration->dispose();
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