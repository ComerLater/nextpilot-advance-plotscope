#include "platform/configuration/common/configurationService.h"
#include "workbench/services/editor/common/editorService.h"
#include "workbench/contrib/preferences/browser/preferences.contribution.h"

#include "platform/configuration/common/configurationService.h"
#include "workbench/contrib/preferences/browser/settingsEditor2.h"
#include "workbench/contrib/preferences/browser/settingsWidgets.h"
#include "base/common/errors.h"
#include "workbench/common/contributions.h"
#include "workbench/services/lifecycle/common/lifecycle.h"
#include "workbench/common/views.h"
#include "workbench/services/editor/browser/editorResolverService.h"
#include "platform/commands/common/commands.h"

#include <QDebug>

namespace nextpilot::plotscope::workbench::settings {

using nextpilot::plotscope::commands::ICommandMetadata;
using nextpilot::plotscope::commands::ICommandService;
using nextpilot::plotscope::foundation::Result;
using nextpilot::plotscope::instantiation::InstantiationService;

namespace {

constexpr const char *kOwner = "core.settings";
constexpr const char *kOpenSettingsCommand = "workbench.action.openSettings";

} // namespace

IExtensionContributions settingsContributes()
{
    IExtensionContributions doc;
    doc.owner = QString::fromLatin1(kOwner);

    ContributedCustomEditor editor;
    editor.viewType = SettingsEditor2::viewType();
    editor.displayName = QStringLiteral("设置");
    editor.priority = -10;
    ContributedEditorSelector selector;
    selector.mime = QStringLiteral("application/json");
    editor.selector.append(selector);
    doc.customEditors.append(editor);

    return doc;
}

namespace {

// 对位基准 preferences.contribution.ts:1519 的 `registerWorkbenchContribution2(PreferencesActionsContribution.ID, PreferencesActionsContribution, BlockStartup)`：
// 进程级注册一次，factory 由容器给 accessor，不在这里塞外部实例。
struct SettingsContributionRegistration
{
    SettingsContributionRegistration()
    {
        registerWorkbenchContribution2(QString::fromLatin1(kOwner),
                                       nextpilot::plotscope::instantiation::SyncDescriptor<IWorkbenchContribution>(
                                           [](const nextpilot::plotscope::instantiation::ServicesAccessor &a) {
                                               return new PreferencesActionsContribution(a);
                                           }),
                                       LifecyclePhase::Starting);
    }
};
const SettingsContributionRegistration g_settingsContributionRegistration;

} // namespace

PreferencesActionsContribution::PreferencesActionsContribution(const instantiation::ServicesAccessor &accessor)
    : m_configuration(accessor.get(Extensions::ConfigSpecs))
{
    // 对位基准：ctor 经 ServicesAccessor 取依赖并完成装配（原 initialize 逻辑并入构造）。
    auto *declarations = &viewsRegistry();
    auto *editorResolver = accessor.get(Extensions::EditorResolverService);
    if (!declarations || !editorResolver)
    {
        qWarning() << "[PreferencesActionsContribution] 壳服务缺失，设置入口不可用";
        return;
    }

    if (!m_configuration)
    {
        qWarning() << "[PreferencesActionsContribution] 配置声明服务缺失，设置页不可用";
        return;
    }

    const QString owner = QString::fromLatin1(kOwner);
    // 声明先于 provider：registerEditor 要求 viewType 已声明；两块先校验再写，失败即早退。
    const IExtensionContributions doc = settingsContributes();
    if (!declarations->validate(doc, owner) || !editorResolver->validate(doc, owner))
    {
        qWarning() << "[PreferencesActionsContribution] 设置声明未登记（全局 id 冲突）";
        return;
    }
    declarations->declare(doc, owner);
    editorResolver->declare(doc, owner);
    m_declarations = declarations;
    m_editorResolver = editorResolver;

    m_provider = std::make_unique<SettingsEditor2>(*m_configuration);
    m_providerRegistration = m_editorResolver->registerEditor(SettingsEditor2::viewType(), m_provider.get(), owner);
    if (!m_providerRegistration)
    {
        // provider 失败不能留下已 declare 的半套状态；回滚声明后不再注册命令。
        m_declarations->undeclare(owner);
        m_editorResolver->undeclare(owner);
        m_provider.reset();
        m_declarations = nullptr;
        m_editorResolver = nullptr;
        qWarning() << "[PreferencesActionsContribution] 设置 provider 注册失败，已回滚声明";
        return;
    }

    ICommandMetadata metadata;
    metadata.id = QString::fromLatin1(kOpenSettingsCommand);
    metadata.title = QStringLiteral("打开设置");
    metadata.category = QStringLiteral("首选项");
    metadata.provider = owner;
    if (!nextpilot::plotscope::commands::commandsRegistry().addCommandMetadata(metadata))
        qWarning() << "[PreferencesActionsContribution] 命令元数据登记失败:" << metadata.id;

    // 命令元数据在 Starting 就挂好（命令面板 build 时可见）；editorService 由 Workbench::build
    // 才注册。对位 VSCode `ICommandHandler`：handler 首参是 ServicesAccessor，执行时现取服务，
    // 不捕获构造期的 InstantiationService 引用（消除悬空）。
    m_commandRegistered = nextpilot::plotscope::commands::commandsRegistry().registerCommand(
        QString::fromLatin1(kOpenSettingsCommand),
        [](const instantiation::ServicesAccessor &accessor, const QVariantMap &args) {
            auto *editors = accessor.get(Extensions::EditorService);
            if (!editors)
                return Result<QVariant>(nextpilot::plotscope::foundation::Error{QStringLiteral("NoEditorService"),
                                                                                QStringLiteral("编辑器服务未就绪")});
            IResourceEditorInput ref{QStringLiteral("settings:"), QStringLiteral("application/json"),
                                     QStringLiteral("设置")};
            QWidget *page = editors->openEditor(SettingsEditor2::viewType(), ref);
            if (!page)
                return nextpilot::plotscope::foundation::Result<QVariant>(nextpilot::plotscope::foundation::Error{
                    QStringLiteral("NoView"), QStringLiteral("设置编辑器未能打开")});

            const QString section = args.value(QStringLiteral("section")).toString();
            if (!section.isEmpty())
            {
                auto *settings = qobject_cast<SettingsEditorWidget *>(page);
                if (!settings || !settings->focusSection(section))
                    return Result<QVariant>(nextpilot::plotscope::foundation::Error{
                        QStringLiteral("FocusFailed"), QStringLiteral("设置分组聚焦失败")});
            }
            return Result<QVariant>(QVariant(true));
        });
    if (!m_commandRegistered)
        qWarning() << "[PreferencesActionsContribution] 命令注册失败: workbench.action.openSettings";
}

void PreferencesActionsContribution::dispose()
{
    if (m_commandRegistered && !nextpilot::plotscope::commands::commandsRegistry().unregisterCommand(
                                   QString::fromLatin1(kOpenSettingsCommand)))
        qWarning() << "[PreferencesActionsContribution] 命令注销失败，可能仍留有旧 handler";
    m_commandRegistered = false;
    // removeCommandMetadata(owner) 按 metadata.provider 过滤（不是按 command id）；
    // 构造期 metadata.provider = core.settings，所以这里传 owner 是正确的。
    nextpilot::plotscope::commands::commandsRegistry().removeCommandMetadata(QString::fromLatin1(kOwner));

    m_providerRegistration.reset(); // 先从 registry 移除借用引用
    m_provider.reset();             // 再销毁 provider，避免裸指针悬空
    if (m_declarations)
        m_declarations->undeclare(QString::fromLatin1(kOwner));
    if (m_editorResolver)
        m_editorResolver->undeclare(QString::fromLatin1(kOwner));
    m_declarations = nullptr;
    m_editorResolver = nullptr;
}

} // namespace nextpilot::plotscope::workbench::settings
