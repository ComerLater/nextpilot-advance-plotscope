#include "platform/theme/common/themeService.h"
#include "explorerFileContrib.h"

#include "explorerViewlet.h"
#include "workbench/contrib/files/browser/editors/textFileEditorTracker.h"

#include "platform/commands/common/commands.h"
#include "workbench/common/contributions.h"
#include "workbench/services/lifecycle/common/lifecycle.h"
#include "workbench/common/views.h"
#include "workbench/services/editor/browser/editorResolverService.h"
#include "platform/instantiation/common/instantiationService.h"
#include "platform/workspace/common/workspace.h"

#include <QDebug>
#include <QWidget>

namespace nextpilot::plotscope::workbench::files {

using nextpilot::plotscope::commands::ICommandService;

namespace {

constexpr const char *kOwner = "core.workbench.files";

ContributedViewContainer activityContainer()
{
    ContributedViewContainer activity;
    activity.id = fileExplorerActivityId();
    activity.title = QStringLiteral("资源管理器");
    activity.area = QStringLiteral("activitybar");
    activity.icon = QStringLiteral("file_open");
    activity.order = 0;
    activity.panelTypes << fileExplorerViewId();
    return activity;
}

ContributedViewContainer sidebarContainer()
{
    ContributedViewContainer sidebar;
    sidebar.id = fileExplorerContainerId();
    sidebar.title = QStringLiteral("资源管理器");
    sidebar.area = QStringLiteral("sidebar");
    sidebar.icon = QStringLiteral("file_open");
    sidebar.order = 0;
    return sidebar;
}

ContributedView fileView()
{
    ContributedView view;
    view.id = fileExplorerViewId();
    view.name = QStringLiteral("资源管理器");
    view.container = fileExplorerContainerId();
    view.icon = QStringLiteral("file_open");
    view.order = 0;
    return view;
}

ContributedCustomEditor textEditor()
{
    ContributedCustomEditor editor;
    editor.viewType = textEditorViewType();
    editor.displayName = QStringLiteral("文本编辑器");
    ContributedEditorSelector selector;
    selector.mime = QStringLiteral("text/plain");
    editor.selector << selector;
    editor.priority = 0;
    return editor;
}

} // namespace

QString fileExplorerViewId() { return QStringLiteral("workbench.explorer.fileView"); }
QString fileExplorerActivityId() { return QStringLiteral("workbench.view.explorer"); }
QString fileExplorerContainerId() { return QStringLiteral("workbench.explorer"); }
QString textEditorViewType() { return QStringLiteral("workbench.editor.text"); }
QString fileExplorerOwner() { return QString::fromLatin1(kOwner); }

ContributesDoc fileExplorerContributes()
{
    ContributesDoc doc;
    doc.owner = fileExplorerOwner();
    doc.viewContainers << activityContainer() << sidebarContainer();
    doc.views << fileView();
    doc.customEditors << textEditor();
    return doc;
}

namespace {

// 对位基准模块顶层的 `registerWorkbenchContribution2('workbench.contrib.fileExplorer', FileExplorerContribution, BlockStartup)`：
// 进程级注册一次；workspaceFolder 从容器里的 workspace 服务取，不在这里塞外部参数。
struct FileExplorerContributionRegistration
{
    FileExplorerContributionRegistration()
    {
        registerWorkbenchContribution2(fileExplorerOwner(),
                                       nextpilot::plotscope::instantiation::SyncDescriptor<IWorkbenchContribution>(
                                           [](const nextpilot::plotscope::instantiation::ServicesAccessor &a) {
                                               const auto *workspace = a.get(Extensions::WorkspaceService);
                                               return new FileExplorerContribution(
                                                   workspace ? workspace->workspaceFolders().value(0) : QString());
                                           }),
                                       LifecyclePhase::Starting);
    }
};
const FileExplorerContributionRegistration g_fileExplorerContributionRegistration;

} // namespace

FileExplorerContribution::FileExplorerContribution(QString workspaceFolder)
    : m_workspaceFolder(std::move(workspaceFolder))
{
}

FileExplorerContribution::~FileExplorerContribution() { dispose(); }

void FileExplorerContribution::initialize(nextpilot::plotscope::instantiation::InstantiationService &services)
{
    // 对位 VSCode ExplorerViewletViewsContribution：声明面（views/customEditors）与运行层
    // provider 由 contribution 自包含地挂进各注册表。这些表在组合根早期就绪，早于
    // build——因此 contribution 走 BlockStartup(Starting) 阶段即可，稳定早于默认面板 openView。
    m_theme = services.accessor().get(Extensions::ThemeService);
    m_declarations = services.accessor().get(Extensions::ViewsRegistry);
    m_providers = services.accessor().get(Extensions::ViewProviderRegistry);
    m_editorResolver = services.accessor().get(Extensions::EditorResolverService);
    if (!m_declarations || !m_providers || !m_editorResolver)
    {
        qWarning() << "files: 视图注册表未就绪，File Explorer 不注册";
        return;
    }

    // 工作区根从 IWorkspaceContextService 取——与 workspace 服务共享同一份事实，
    // 避免入口构造参数与服务各持一份产生分歧；无服务时回退到构造参数。
    QString root = m_workspaceFolder;
    if (auto *workspace = services.accessor().get(Extensions::WorkspaceService))
    {
        const QStringList folders = workspace->workspaceFolders();
        if (!folders.isEmpty())
            root = folders.first();
    }
    const QString owner = fileExplorerOwner();
    // 声明先于 provider：registerEditor 要求 viewType 已声明。
    // 两块先各自 validate 再写（整份登记或整份拒绝），失败即早退，不留半挂载。
    const ContributesDoc doc = fileExplorerContributes();
    if (!m_declarations->validate(doc, owner) || !m_editorResolver->validate(doc, owner))
    {
        m_declarations = nullptr;
        m_providers = nullptr;
        m_editorResolver = nullptr;
        qWarning() << "files: 视图声明未登记（全局 id 冲突），File Explorer 不注册";
        return;
    }
    m_declarations->declare(doc, owner);
    m_editorResolver->declare(doc, owner);

    const bool viewRegistered = m_providers->add(
        fileExplorerViewId(),
        [root](Workbench &workbench, ICommandService &, QWidget *parent) {
            return new FileExplorerView(workbench, root, parent);
        },
        owner);
    if (!viewRegistered)
    {
        rollback(owner);
        qWarning() << "files: File Explorer view provider 注册失败，已回滚声明";
        return;
    }

    m_textProvider = std::make_unique<TextEditorProvider>(m_theme);
    m_textRegistration = m_editorResolver->registerEditor(textEditorViewType(), m_textProvider.get(), owner);
    if (!m_textRegistration)
    {
        m_textProvider.reset();
        rollback(owner);
        qWarning() << "files: 文本编辑器 provider 注册失败，已回滚声明";
    }
}

void FileExplorerContribution::rollback(const QString &owner)
{
    if (m_declarations)
        m_declarations->undeclare(owner);
    if (m_editorResolver)
        m_editorResolver->undeclare(owner);
    if (m_providers)
        m_providers->unregisterOwner(owner);
    m_declarations = nullptr;
    m_providers = nullptr;
    m_editorResolver = nullptr;
}

void FileExplorerContribution::dispose()
{
    m_textRegistration.reset();
    m_textProvider.reset();
    rollback(fileExplorerOwner());
}

} // namespace nextpilot::plotscope::workbench::files
