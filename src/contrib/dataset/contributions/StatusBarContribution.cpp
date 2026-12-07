#include "StatusBarContribution.h"

#include "DataService.h"
#include "DatasetRegistry.h"
#include "workbench/services/statusbar/browser/statusbar.h"

#include <QString>

#include <memory>

namespace nextpilot::plotscope::contrib::data {

using nextpilot::plotscope::data::dataService;

namespace {

constexpr const char *kDatasetCountEntryId = "data.dataset.count";
constexpr const char *kLoadProgressEntryId = "data.load.progress";

} // namespace

StatusBarContribution::StatusBarContribution(const instantiation::ServicesAccessor &accessor)
{
    using namespace nextpilot::plotscope;
    m_statusbar = accessor.get(workbench::Extensions::StatusbarService);

    m_registered = true;
    registerDatasetCount();
    registerLoadProgress();
}

StatusBarContribution::~StatusBarContribution() { unregister(); }

void StatusBarContribution::dispose() { unregister(); }

void StatusBarContribution::unregister()
{
    if (!m_registered)
        return;
    if (m_datasetCountEntry)
    {
        m_datasetCountEntry->dispose();
        m_datasetCountEntry = nullptr;
    }
    for (auto &d : m_otherEntries)
        if (d)
            d->dispose();
    m_otherEntries.clear();
    m_registered = false;
}

void StatusBarContribution::registerDatasetCount()
{
    using namespace nextpilot::plotscope;
    if (!m_statusbar)
        return;
    auto *service = dataService();
    if (!service)
        return;

    workbench::IStatusbarEntry entry;
    entry.name = QStringLiteral("Dataset Count");
    entry.text = QStringLiteral("数据集: 0");
    entry.ariaLabel = QStringLiteral("数据集数量");
    entry.tooltip = QStringLiteral("已载入数据集数量");
    entry.extensionId = QStringLiteral("data");
    m_datasetCountEntry = m_statusbar->addEntry(entry, QString::fromLatin1(kDatasetCountEntryId),
                                                workbench::StatusbarAlignment::LEFT, 10);

    // 订阅数据中枢变化更新计数（QObject 信号 → lambda；context 用发送者本身，随 registry 自动断连）。
    QObject::connect(&service->datasets(), &dataset::DatasetRegistry::datasetAdded, &service->datasets(),
                     [this](dataset::DatasetId) { updateDatasetCount(); });
    QObject::connect(&service->datasets(), &dataset::DatasetRegistry::datasetRemoved, &service->datasets(),
                     [this](dataset::DatasetId) { updateDatasetCount(); });
}

void StatusBarContribution::registerLoadProgress()
{
    using namespace nextpilot::plotscope;
    if (!m_statusbar)
        return;
    workbench::IStatusbarEntry entry;
    entry.name = QStringLiteral("Data Load Progress");
    entry.text = QStringLiteral("就绪");
    entry.ariaLabel = QStringLiteral("数据加载进度");
    entry.tooltip = QStringLiteral("数据文件载入状态");
    entry.extensionId = QStringLiteral("data");
    // 推模式条目：addEntry 登记后由 updateEntry(id,text) 更新文案（data.load 侧按 id 推）。
    auto token = m_statusbar->addEntry(entry, QString::fromLatin1(kLoadProgressEntryId),
                                       workbench::StatusbarAlignment::LEFT, 20);
    if (token)
        m_otherEntries.append(std::shared_ptr<base::IDisposable>(std::move(token)));
}

void StatusBarContribution::updateDatasetCount()
{
    auto *service = dataService();
    if (!m_datasetCountEntry || !service)
        return;
    workbench::IStatusbarEntry entry;
    entry.text = QStringLiteral("数据集: %1").arg(service->datasets().ids().size());
    entry.name = QStringLiteral("Dataset Count");
    m_datasetCountEntry->update(entry);
}

} // namespace nextpilot::plotscope::contrib::data

namespace {

// 静态自注册 TU：对位 VSCode 模块副作用导入（noexcept + make_unique().release()）。
struct StatusBarContributionRegistrar
{
    StatusBarContributionRegistrar() noexcept
    {
        using namespace nextpilot::plotscope;
        workbench::registerWorkbenchContribution2(
            QStringLiteral("core.data.statusBar"),
            [](const instantiation::ServicesAccessor &a) {
                return std::make_unique<contrib::data::StatusBarContribution>(a).release();
            },
            // 中枢在 BlockStartup 就位；本贡献订阅中枢信号，放 Ready 相取用。
            workbench::WorkbenchPhase::BlockRestore);
    }
};
[[maybe_unused]] const StatusBarContributionRegistrar g_statusBarContributionRegistered;

} // namespace
