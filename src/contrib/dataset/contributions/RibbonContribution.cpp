#include "RibbonContribution.h"

#include "ParserService.h"
#include "platform/actions/common/actions.h"
#include "workbench/common/contributions.h"

#include <QVariant>

#include <memory>

namespace nextpilot::plotscope::contrib::data {

namespace {

// 菜单元数据的 owner：沿用拆分前的两个 owner，撤销按 owner 精确回收。
constexpr const char *kOwnerDataset = "core.data";
constexpr const char *kOwnerLoad = "core.dataLoad";

constexpr const char *kRibbonPage = "ribbon.page.data";
constexpr const char *kGroupCommon = "ribbon.group.data.common";
constexpr const char *kGroupSources = "ribbon.group.data.sources";

constexpr const char *kDatasetAdd = "data.dataset.add";
constexpr const char *kDatasetClear = "data.dataset.clear";
constexpr const char *kDatasetList = "data.dataset.list";
constexpr const char *kCmdLoad = "data.load";

} // namespace

RibbonContribution::RibbonContribution(const instantiation::ServicesAccessor &)
{
    m_registered = true;
    try
    {
        registerDatasetGroup();
        registerSourceGallery();
    }
    catch (...)
    {
        unregister();
        throw;
    }
}

RibbonContribution::~RibbonContribution() { unregister(); }

void RibbonContribution::dispose() { unregister(); }

void RibbonContribution::unregister()
{
    if (!m_registered)
        return;
    for (auto &d : m_disposables)
        if (d)
            d->dispose();
    m_disposables.clear();
    workbench::menuRegistry().removeMenuMetadata(QString::fromLatin1(kOwnerDataset));
    workbench::menuRegistry().removeMenuMetadata(QString::fromLatin1(kOwnerLoad));
    m_registered = false;
}

void RibbonContribution::registerDatasetGroup()
{
    using namespace nextpilot::plotscope;
    auto &menus = workbench::menuRegistry();
    const QString owner = QString::fromLatin1(kOwnerDataset);
    const QString page = QString::fromLatin1(kRibbonPage);
    const QString group = QString::fromLatin1(kGroupCommon);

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
        {kDatasetAdd, "新建数据集", "add", 0, true},
        {kDatasetList, "数据集列表", "list", 1, false},
        {kDatasetClear, "清空数据集", "trash", 2, false},
    };
    for (const Action &a : kActions)
    {
        const QString id = QString::fromLatin1(a.id);
        auto item = menus.appendMenuItem(
            workbench::MenuId::menubar(page),
            workbench::RibbonMenuItem(id, group, QString(), QVariant(), a.order, owner, QString::fromUtf8(a.label),
                                      QString::fromLatin1(a.icon), id, false, a.large, QString()));
        if (item)
            m_disposables.append(std::shared_ptr<base::IDisposable>(std::move(item)));
    }
}

void RibbonContribution::registerSourceGallery()
{
    using namespace nextpilot::plotscope;
    auto &menus = workbench::menuRegistry();
    const QString owner = QString::fromLatin1(kOwnerLoad);
    const QString page = QString::fromLatin1(kRibbonPage);

    menus.registerMenuGroup(page, QString::fromLatin1(kGroupSources), QStringLiteral("数据源"), 1, owner);

    // 来源画廊：每个已注册解析器一个条目，value=解析器 id（作为 data.load 的 format 参数）。
    // 对位老 DataModule 的 data.source.<id>，但点击行为改走 data.load 命令（无 Intent）。
    const QStringList formatIds = parser::ParserService::ids();
    for (int i = 0; i < formatIds.size(); ++i)
    {
        const QString &format = formatIds.at(i);
        auto item = menus.appendMenuItem(
            workbench::MenuId::menubar(page),
            workbench::RibbonMenuItem(QString::fromLatin1(kCmdLoad), QString::fromLatin1(kGroupSources), QString(),
                                      QVariant(format), i, owner, format, QStringLiteral("file_open"),
                                      QString::fromLatin1(kCmdLoad), false, false, QStringLiteral("文件格式")));
        if (item)
            m_disposables.append(std::shared_ptr<base::IDisposable>(std::move(item)));
    }
}

} // namespace nextpilot::plotscope::contrib::data

namespace {

// 静态自注册 TU：对位 VSCode 模块副作用导入（noexcept + make_unique().release()）。
struct RibbonContributionRegistrar
{
    RibbonContributionRegistrar() noexcept
    {
        using namespace nextpilot::plotscope;
        workbench::registerWorkbenchContribution2(
            QStringLiteral("core.data.ribbon"),
            [](const instantiation::ServicesAccessor &a) {
                return std::make_unique<contrib::data::RibbonContribution>(a).release();
            },
            // 「数据」页被数据浏览器的活动栏容器引用，页要早于视图声明就位。
            workbench::WorkbenchPhase::BlockStartup);
    }
};
[[maybe_unused]] const RibbonContributionRegistrar g_ribbonContributionRegistered;

} // namespace
