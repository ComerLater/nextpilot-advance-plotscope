#include "CommandsContribution.h"

#include "DataDialogs.h"
#include "DataService.h"
#include "Dataset.h"
#include "DatasetRegistry.h"
#include "ParserService.h"
#include "platform/actions/common/actions.h"
#include "platform/commands/common/commands.h"
#include "workbench/common/contributions.h"
#include "workbench/services/editor/common/editorService.h"
#include "workbench/services/statusbar/browser/statusbar.h"

#include <QApplication>
#include <QCoreApplication>
#include <QUrl>
#include <QVariant>
#include <QVariantMap>

#include <memory>

namespace nextpilot::plotscope::contrib::data {

using nextpilot::plotscope::data::dataService;
using nextpilot::plotscope::foundation::Result;

namespace {

// 命令呈现的 provider：沿用拆分前的两个 owner，命令面板归属不变。
constexpr const char *kOwnerDataset = "core.data";
constexpr const char *kOwnerLoad = "core.dataLoad";

constexpr const char *kDatasetAdd = "data.dataset.add";
constexpr const char *kDatasetClear = "data.dataset.clear";
constexpr const char *kDatasetList = "data.dataset.list";
constexpr const char *kCmdLoad = "data.load";
constexpr const char *kCmdPick = "data.load.pick";
constexpr const char *kCmdRecent = "data.recent";
constexpr const char *kProgressEntryId = "data.load.progress";
constexpr const char *kDataTableViewType = "workbench.editor.dataTable";

using namespace nextpilot::plotscope;

// 处理器在调用时取中枢：不与中枢宿主贡献的构造顺序耦合。
QVariant executeDatasetAdd(const QVariantMap &args)
{
    auto *service = dataService();
    if (!service)
        return QVariant(false);
    const QString name = args.value(QStringLiteral("name")).toString();
    dataset::Dataset ds(name.isEmpty() ? QStringLiteral("dataset") : name);
    const dataset::DatasetId id = service->datasets().add(std::move(ds));
    return QVariant(static_cast<qlonglong>(id));
}

QVariant executeDatasetClear(const QVariantMap &)
{
    auto *service = dataService();
    if (!service)
        return QVariant(false);
    service->datasets().clear();
    return QVariant(true);
}

QVariant executeDatasetList(const QVariantMap &)
{
    auto *service = dataService();
    if (!service)
        return QStringList();
    QStringList lines;
    for (dataset::DatasetId id : service->datasets().ids())
    {
        const nextpilot::plotscope::dataset::Dataset *ds =
            nextpilot::plotscope::dataset::asConstDataset(service->datasets().get(id));
        lines.append(QStringLiteral("#%1 %2").arg(id).arg(ds ? ds->name() : QStringLiteral("?")));
    }
    return lines;
}

// dataset:/<id>/<table>：数据表格 customEditor 的资源形态。
// 表名按 URI 段编码，避免 #/? 被 QUrl 当 fragment/query 截断；解析端对应解码。
QString dataTableRef(int datasetId, const QString &table)
{
    return QStringLiteral("dataset:/%1/%2").arg(datasetId).arg(QString::fromLatin1(QUrl::toPercentEncoding(table)));
}

// 载入主数据集并打开数据表格页。返回 dataset id（失败返回 kInvalidDataset）。
int loadAndOpen(nextpilot::plotscope::data::DataService *service,
                nextpilot::plotscope::workbench::IEditorService *editors, const QString &path, const QString &format)
{
    if (!service || path.isEmpty())
        return nextpilot::plotscope::dataset::kInvalidDataset;

    QStringList parsers;
    if (!format.isEmpty())
        parsers << format;
    const Result<int> loaded = service->orchestrator().openFile(path, parsers);
    if (!loaded.ok())
        return nextpilot::plotscope::dataset::kInvalidDataset;

    const int id = loaded.value();
    if (!editors)
        return id;

    const nextpilot::plotscope::dataset::Dataset *ds =
        nextpilot::plotscope::dataset::asConstDataset(service->datasets().get(id));
    if (ds && !ds->tableNames().isEmpty())
    {
        nextpilot::plotscope::workbench::IResourceEditorInput ref;
        ref.resource = dataTableRef(id, ds->tableNames().first());
        ref.mime = QStringLiteral("application/x-dataset-table");
        ref.label = ds->name();
        editors->openEditor(QString::fromLatin1(kDataTableViewType), ref);
    }
    return id;
}

} // namespace

CommandsContribution::CommandsContribution(const instantiation::ServicesAccessor &accessor)
{
    using namespace nextpilot::plotscope;
    m_commands = accessor.get(workbench::Extensions::CommandService);
    m_editors = accessor.get(workbench::Extensions::EditorService);
    m_statusbar = accessor.get(workbench::Extensions::StatusbarService);

    m_registered = true;
    // 注册失败时构造抛异常，析构不会执行；回滚已登记项，避免残留。
    try
    {
        registerDatasetCommands();
        registerLoadCommands();
    }
    catch (...)
    {
        unregister();
        throw;
    }
}

CommandsContribution::~CommandsContribution() { unregister(); }

void CommandsContribution::dispose() { unregister(); }

void CommandsContribution::unregister()
{
    if (!m_registered)
        return;
    for (auto &d : m_disposables)
        if (d)
            d->dispose();
    m_disposables.clear();
    commands::commandsRegistry().removeCommandPresentations(QString::fromLatin1(kOwnerDataset));
    commands::commandsRegistry().removeCommandPresentations(QString::fromLatin1(kOwnerLoad));
    m_registered = false;
}

void CommandsContribution::registerDatasetCommands()
{
    using namespace nextpilot::plotscope;
    auto reg = [this](const char *id, commands::CommandHandler handler) {
        auto token = commands::commandsRegistry().registerCommand(QString::fromLatin1(id), std::move(handler));
        if (token)
            m_disposables.append(std::shared_ptr<base::IDisposable>(std::move(token)));
    };
    reg(kDatasetAdd, &executeDatasetAdd);
    reg(kDatasetClear, &executeDatasetClear);
    reg(kDatasetList, &executeDatasetList);

    auto &cmds = commands::commandsRegistry();
    const QString owner = QString::fromLatin1(kOwnerDataset);
    struct Meta
    {
        const char *id;
        const char *title;
        const char *icon;
        bool large;
    };
    static const Meta kMetas[] = {
        {kDatasetAdd, "新建数据集", "add", true},
        {kDatasetList, "数据集列表", "list", false},
        {kDatasetClear, "清空数据集", "trash", false},
    };
    for (const Meta &m : kMetas)
    {
        commands::CommandPresentation meta;
        meta.id = QString::fromLatin1(m.id);
        meta.title = QString::fromUtf8(m.title);
        meta.category = QStringLiteral("数据");
        meta.icon = QString::fromLatin1(m.icon);
        meta.provider = owner;
        meta.large = m.large;
        cmds.addCommandPresentation(meta);
    }
}

void CommandsContribution::registerLoadCommands()
{
    using namespace nextpilot::plotscope;

    // data.load：按 path(+format) 摄取并打开表格；供命令面板/脚本/画廊直接调用。
    auto loadHandler = [this](const QVariantMap &args) -> QVariant {
        const QString path = args.value(QStringLiteral("path")).toString();
        // 画廊入口经 dispatcher 把格式放进 data；命令面板/脚本走 format。两者都收。
        const QString format = args.value(QStringLiteral("format")).toString().isEmpty()
                                   ? args.value(QStringLiteral("data")).toString()
                                   : args.value(QStringLiteral("format")).toString();
        if (m_statusbar)
        {
            m_statusbar->updateEntry(QString::fromLatin1(kProgressEntryId), QStringLiteral("加载中…"));
            QCoreApplication::processEvents(); // 让阻塞摄取前的"加载中"有机会绘制
        }
        const int id = loadAndOpen(dataService(), m_editors, path, format);
        if (id != dataset::kInvalidDataset && m_commands)
        {
            // 加载成功记入最近文件（data.recent 命令读写同一处，不复制 QSettings key）。
            QVariantMap recentArgs;
            recentArgs.insert(QStringLiteral("path"), path);
            m_commands->executeCommand(QString::fromLatin1(kCmdRecent), recentArgs);
        }
        if (m_statusbar)
            m_statusbar->updateEntry(QString::fromLatin1(kProgressEntryId), id == dataset::kInvalidDataset
                                                                                ? QStringLiteral("加载失败")
                                                                                : QStringLiteral("就绪"));
        return QVariant(static_cast<qlonglong>(id));
    };
    auto loadToken =
        commands::commandsRegistry().registerCommand(QString::fromLatin1(kCmdLoad), std::move(loadHandler));
    if (loadToken)
        m_disposables.append(std::shared_ptr<base::IDisposable>(std::move(loadToken)));

    // data.load.pick：1:1 重建老 ImportDialog（格式选择/后缀嗅探/解析选项/文件预览），
    // 收集 path/format/options 后走 data.load（与 CLI/脚本同路径，headless 不会触发）。
    auto pickHandler = [this](const QVariantMap &) -> QVariant {
        QWidget *parent = QApplication::activeWindow();
        const QStringList parserIds = parser::ParserService::ids();
        const auto picked = contrib::data::runImportDialog(parserIds, QString(), parent);
        if (!picked.accepted)
            return QVariant(false);
        QVariantMap args;
        args.insert(QStringLiteral("path"), picked.path);
        if (!picked.format.isEmpty())
            args.insert(QStringLiteral("format"), picked.format);
        if (!picked.optionsJson.isEmpty())
            args.insert(QStringLiteral("options"), picked.optionsJson);
        return m_commands ? m_commands->executeCommand(QString::fromLatin1(kCmdLoad), args) : QVariant(false);
    };
    auto pickToken =
        commands::commandsRegistry().registerCommand(QString::fromLatin1(kCmdPick), std::move(pickHandler));
    if (pickToken)
        m_disposables.append(std::shared_ptr<base::IDisposable>(std::move(pickToken)));

    auto &cmds = commands::commandsRegistry();
    const QString owner = QString::fromLatin1(kOwnerLoad);
    commands::CommandPresentation pickMeta;
    pickMeta.id = QString::fromLatin1(kCmdPick);
    pickMeta.title = QStringLiteral("打开数据文件…");
    pickMeta.category = QStringLiteral("数据");
    pickMeta.icon = QStringLiteral("folder_open");
    pickMeta.provider = owner;
    cmds.addCommandPresentation(pickMeta);

    // 画廊各条目共享 data.load 这一条呈现（按 id 唯一）：格式差异由菜单项 label/value 承载。
    commands::CommandPresentation loadMeta;
    loadMeta.id = QString::fromLatin1(kCmdLoad);
    loadMeta.title = QStringLiteral("按格式加载数据");
    loadMeta.category = QStringLiteral("数据");
    loadMeta.icon = QStringLiteral("file_open");
    loadMeta.provider = owner;
    cmds.addCommandPresentation(loadMeta);
}

} // namespace nextpilot::plotscope::contrib::data

namespace {

// 静态自注册 TU：对位 VSCode 模块副作用导入（noexcept + make_unique().release()）。
struct CommandsContributionRegistrar
{
    CommandsContributionRegistrar() noexcept
    {
        using namespace nextpilot::plotscope;
        workbench::registerWorkbenchContribution2(
            QStringLiteral("core.data.commands"),
            [](const instantiation::ServicesAccessor &a) {
                return std::make_unique<contrib::data::CommandsContribution>(a).release();
            },
            // 命令与 Ribbon 一起在启动阻塞相就位，早于 Ready 相的状态栏与浏览器。
            workbench::WorkbenchPhase::BlockStartup);
    }
};
[[maybe_unused]] const CommandsContributionRegistrar g_commandsContributionRegistered;

} // namespace
