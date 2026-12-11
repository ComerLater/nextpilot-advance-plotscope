#include "DataWorkbenchContribution.h"

#include "DatasetService.h"
#include "recording/Recorders.h"
#include "Dataset.h"
#include "DatasetTable.h"
#include "platform/actions/common/actions.h"
#include "platform/commands/common/commands.h"
#include "platform/instantiation/common/extensions.h"
#include "workbench/common/contributions.h"
#include "workbench/services/statusbar/browser/statusbar.h"

#include <QDebug>
#include <QVariant>
#include <QVariantMap>
#include <QVector>

#include <algorithm>
#include <memory>

namespace nextpilot::plotscope::contrib::data {

namespace {

constexpr const char *kOwner = "core.data";
constexpr const char *kRibbonPage = "ribbon.page.data";
constexpr const char *kRibbonGroup = "ribbon.group.data.common";

// 数据命令 id：沿用数据模块的领域语义，处理器只作用于进程级数据中枢（DatasetTable）。
constexpr const char *kDatasetAdd = "data.dataset.add";
constexpr const char *kDatasetClear = "data.dataset.clear";
constexpr const char *kDatasetList = "data.dataset.list";

using namespace nextpilot::plotscope;

// 存活贡献持有中枢的栈：后构造者持有全局访问器，销毁时回退到上一个存活者。
// rec::Recorders 服务登记：实现归 ps_recording，登记在数据域装配点（ps_recording
// 不反向依赖骨架装配面）。对位 VSCode 中领域服务由宿主装配段注册的形态。
struct RecordersServiceRegistrar
{
    RecordersServiceRegistrar() noexcept
    {
        instantiation::registerSingleton(
            rec::kRecordersService,
            instantiation::SyncDescriptor<rec::Recorders>([](const instantiation::ServicesAccessor &) {
                // 不用裸 new，满足 clang-tidy 23 的 bugprone-unhandled-exception-at-new；
                // 与 DatasetService.cpp 的注册工厂同一范式（容器借出、不 delete）。
                return std::make_unique<rec::Recorders>().release();
            }));
    }
};
[[maybe_unused]] const RecordersServiceRegistrar g_recordersServiceRegistered;

// 瞬时反馈走 IStatusbarService.flash，与绘图命令（PlotCommands.cpp 的 hintOf/guardReasonOf）
// 同一套机制；headless 场景未注册 statusbar 时静默跳过，不影响命令返回值。
void flashStatus(const instantiation::ServicesAccessor &accessor, const QString &text)
{
    if (auto *statusbar = accessor.get(workbench::Extensions::StatusbarService))
        statusbar->flash(text);
}

QVariant executeDatasetAdd(const instantiation::ServicesAccessor &accessor, const QVariantMap &args)
{
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    if (!service)
        return QVariant(false);
    const QString name = args.value(QStringLiteral("name")).toString();
    const QString label = name.isEmpty() ? QStringLiteral("dataset") : name;
    dataset::Dataset ds(label);
    const dataset::DatasetId id = service->datasets().add(std::move(ds));
    flashStatus(accessor, QStringLiteral("已新建数据集「%1」").arg(label));
    return QVariant(static_cast<qlonglong>(id));
}

QVariant executeDatasetClear(const instantiation::ServicesAccessor &accessor, const QVariantMap &)
{
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    if (!service)
        return QVariant(false);
    service->datasets().clear();
    flashStatus(accessor, QStringLiteral("已清空全部数据集"));
    return QVariant(true);
}

QVariant executeDatasetList(const instantiation::ServicesAccessor &accessor, const QVariantMap &)
{
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    if (!service)
        return QStringList();
    QStringList lines;
    for (dataset::DatasetId id : service->datasets().ids())
    {
        const dataset::Dataset *ds = service->datasets().get(id);
        lines.append(QStringLiteral("#%1 %2").arg(id).arg(ds ? ds->name() : QStringLiteral("?")));
    }
    flashStatus(accessor, QStringLiteral("数据集共 %1 个").arg(lines.size()));
    return lines;
}

} // namespace

DataWorkbenchContribution::DataWorkbenchContribution(const instantiation::ServicesAccessor &accessor)
{
    using namespace nextpilot::plotscope;
    m_accessor = accessor;
    m_commands = accessor.get(workbench::Extensions::CommandService);
    m_statusbar = accessor.get(workbench::Extensions::StatusbarService);

    // 数据中枢由 DI 容器持有（registerSingleton SyncDescriptor），命令经
    // serviceFrom(accessor)=accessor.get(kDatasetServiceId) 取用，无进程级全局指针。
    m_registered = true;

    // 注册失败时构造抛异常，析构不会执行；回滚注册避免残留。
    try
    {
        registerCommands();
        registerRibbon();
        registerStatusbar();
    }
    catch (...)
    {
        unregister();
        throw;
    }
}

DataWorkbenchContribution::~DataWorkbenchContribution() { unregister(); }

void DataWorkbenchContribution::dispose() { unregister(); }

void DataWorkbenchContribution::unregister()
{
    if (!m_registered)
        return;
    for (auto &d : m_disposables)
        if (d)
            d->dispose();
    m_disposables.clear();
    if (m_datasetCountEntry)
    {
        m_datasetCountEntry->dispose();
        m_datasetCountEntry = nullptr;
    }
    commands::commandsRegistry().removeCommandPresentations(QString::fromLatin1(kOwner));
    workbench::menuRegistry().removeMenuMetadata(QString::fromLatin1(kOwner));
    m_registered = false;
}

void DataWorkbenchContribution::registerCommands()
{
    using namespace nextpilot::plotscope;
    auto reg = [this](const char *id, commands::AccessorCommandHandler handler) {
        auto token = commands::commandsRegistry().registerCommand(QString::fromLatin1(id), std::move(handler));
        if (token)
            m_disposables.append(std::shared_ptr<base::IDisposable>(std::move(token)));
    };
    reg(kDatasetAdd, &executeDatasetAdd);
    reg(kDatasetClear, &executeDatasetClear);
    reg(kDatasetList, &executeDatasetList);
}

void DataWorkbenchContribution::registerRibbon()
{
    using namespace nextpilot::plotscope;
    auto &menus = workbench::menuRegistry();
    auto &cmds = commands::commandsRegistry();
    const QString owner = QString::fromLatin1(kOwner);
    const QString page = QString::fromLatin1(kRibbonPage);
    const QString group = QString::fromLatin1(kRibbonGroup);

    menus.registerMenu(page, QStringLiteral("数据"), 2, owner);
    menus.registerMenuGroup(page, group, QStringLiteral("常用"), 0, owner);

    struct Action
    {
        const char *id;
        const char *label;
        const char *icon;
        int order;
        bool large;
    };
    static const Action kActions[] = {
        {kDatasetAdd, "新建数据集", "dataset_add", 0, true},
        {kDatasetList, "数据集列表", "dataset_list", 1, false},
        {kDatasetClear, "清空数据集", "trash", 2, false},
    };
    for (const Action &a : kActions)
    {
        const QString id = QString::fromLatin1(a.id);
        commands::CommandPresentation meta;
        meta.id = id;
        meta.title = QString::fromUtf8(a.label);
        meta.category = QStringLiteral("数据");
        meta.icon = QString::fromLatin1(a.icon);
        meta.provider = owner;
        meta.large = a.large;
        cmds.addCommandPresentation(meta);
        auto item = menus.appendMenuItem(
            workbench::MenuId::menubar(page),
            workbench::RibbonMenuItem(id, group, QString(), QVariant(), a.order, owner, QString::fromUtf8(a.label),
                                      QString::fromLatin1(a.icon), id, false, a.large, QString()));
        if (item)
            m_disposables.append(std::shared_ptr<base::IDisposable>(std::move(item)));
        // 命令面板贡献：与绘图命令 registerOne 同一套机制（对位 VSCode registerAction2
        // 的 f1=true）。此前数据命令只挂 menubar，Ctrl+Shift+P 搜不到。
        if (auto paletteItem = menus.appendMenuItem(workbench::MenuId::commandPalette(),
                                                    workbench::RibbonMenuItem(id, QString(), QString(), QVariant(), 0,
                                                                              owner, QString::fromUtf8(a.label),
                                                                              QString::fromLatin1(a.icon), id)))
            m_disposables.append(std::shared_ptr<base::IDisposable>(std::move(paletteItem)));
    }
}

void DataWorkbenchContribution::registerStatusbar()
{
    using namespace nextpilot::plotscope;
    if (!m_statusbar)
        return;
    auto *service = ::nextpilot::plotscope::data::serviceFrom(m_accessor);
    if (!service)
        return;

    workbench::IStatusbarEntry entry;
    entry.name = QStringLiteral("Dataset Count");
    entry.text = QStringLiteral("数据集: 0");
    entry.ariaLabel = QStringLiteral("数据集数量");
    entry.tooltip = QStringLiteral("已载入数据集数量");
    entry.extensionId = QStringLiteral("data");
    m_datasetCountEntry =
        m_statusbar->addEntry(entry, QStringLiteral("data.dataset.count"), workbench::StatusbarAlignment::LEFT, 10);

    // 订阅数据中枢变化更新计数（QObject 信号 → lambda；context 用发送者本身，随 registry 自动断连）。
    QObject::connect(&service->datasets(), &dataset::DatasetTable::datasetAdded, &service->datasets(),
                     [this](dataset::DatasetId) { updateDatasetCount(); });
    QObject::connect(&service->datasets(), &dataset::DatasetTable::datasetRemoved, &service->datasets(),
                     [this](dataset::DatasetId) { updateDatasetCount(); });
}

void DataWorkbenchContribution::updateDatasetCount()
{
    auto *service = ::nextpilot::plotscope::data::serviceFrom(m_accessor);
    if (!m_datasetCountEntry || !service)
        return;
    workbench::IStatusbarEntry entry;
    entry.text = QStringLiteral("数据集: %1").arg(service->datasets().ids().size());
    entry.name = QStringLiteral("Dataset Count");
    m_datasetCountEntry->update(entry);
}

} // namespace nextpilot::plotscope::contrib::data

namespace {

// 静态自注册 TU：对位 VSCode 模块副作用导入。构造函数 noexcept + factory 用
// make_unique(...).release()——满足 LLVM 23 两条静态初始化检查。
struct DataContributionRegistrar
{
    DataContributionRegistrar() noexcept
    {
        using namespace nextpilot::plotscope;
        workbench::registerWorkbenchContribution2(
            QStringLiteral("core.data"),
            [](const instantiation::ServicesAccessor &a) {
                return std::make_unique<contrib::data::DataWorkbenchContribution>(a).release();
            },
            workbench::WorkbenchPhase::BlockStartup);
    }
};
[[maybe_unused]] const DataContributionRegistrar g_dataContributionRegistered;

} // namespace
