// dataset 工作台贡献验收（doctest）：
//   1. 进程级数据中枢可读写入数据集（Rust kernel 门面 + DatasetRegistry）；
//   2. DataContribution 按 VSCode 机制注册命令与 Ribbon，dispose 精确撤销；
//   3. 数据表格 customEditor provider 识别 dataset:// 资源；
//   4. 两个贡献经 registerWorkbenchContribution2 进入进程级登记表。

#include "doctest/doctest.h"

#include "DataContribution.h"
#include "DataService.h"
#include "DataTableEditorProvider.h"
#include "DataService.h"
#include "Dataset.h"
#include "DatasetRegistry.h"
#include "platform/actions/common/actions.h"
#include "platform/commands/common/commands.h"
#include "platform/instantiation/common/instantiation.h"
#include "workbench/common/contributions.h"

#include <QApplication>
#include <QVariant>
#include <QVariantMap>

#include <memory>

namespace {

using namespace nextpilot::plotscope;
using nextpilot::plotscope::instantiation::InstantiationService;
using nextpilot::plotscope::instantiation::ServiceCollection;

class FakeCommandService final : public commands::ICommandService
{
public:
    QVariant executeCommand(const QString &id, const QVariantMap &args) override
    {
        auto cmd = commands::commandsRegistry().getCommand(id);
        if (!cmd)
            return QVariant();
        return cmd->handler(services, args);
    }
    instantiation::ServicesAccessor services;
};

const char *const kDataCommandIds[] = {"data.dataset.add", "data.dataset.list", "data.dataset.clear"};

} // namespace

TEST_CASE("dataset: 进程级数据中枢可读写数据集")
{
    auto *service = new data::DataService();
    data::setDataService(service);

    auto ds = dataset::Dataset::create(QStringLiteral("flight"), QStringLiteral("csv"));
    ds.addTable(QStringLiteral("imu"), QVector<double>{0.0, 1.0, 2.0});
    ds.addF64Column(QStringLiteral("imu"), QStringLiteral("x"), QStringLiteral("m"), QVector<double>{1.0, 2.0, 3.0});
    const dataset::DatasetId id = service->datasets().add(std::move(ds));

    const dataset::Dataset *stored = service->datasets().get(id);
    REQUIRE(stored != nullptr);
    CHECK(stored->name() == QStringLiteral("flight"));
    CHECK(service->datasets().ids().size() == 1);

    auto channel = stored->channel(QStringLiteral("imu"), QStringLiteral("x"));
    REQUIRE(channel.has_value());
    // clang-tidy 不把 doctest 的 REQUIRE 视为 optional 检查，补显式分支满足分析器。
    if (!channel)
    {
        data::setDataService(nullptr);
        delete service;
        return;
    }
    const auto &view = channel.value();
    CHECK(view.size() == 3);
    CHECK(view.value[2] == 3.0);

    data::setDataService(nullptr);
    delete service;
}

TEST_CASE("dataset: DataContribution 按 VSCode 机制注册命令与 Ribbon，dispose 撤销")
{
    FakeCommandService fake;
    auto collection = std::make_shared<ServiceCollection>();
    collection->set(workbench::Extensions::CommandService, static_cast<commands::ICommandService *>(&fake));
    InstantiationService services(collection);
    fake.services = services.accessor();

    QHash<QString, bool> before;
    for (const char *id : kDataCommandIds)
        before[QString::fromLatin1(id)] = commands::commandsRegistry().hasHandler(QString::fromLatin1(id));

    {
        contrib::data::DataContribution contribution(services.accessor());

        for (const char *id : kDataCommandIds)
        {
            const QString qid = QString::fromLatin1(id);
            CHECK(commands::commandsRegistry().hasHandler(qid));
            const auto *meta = commands::commandsRegistry().getCommandPresentation(qid);
            CHECK(meta != nullptr);
            CHECK(meta->provider == QStringLiteral("core.data"));
        }

        // 命令作用于真实数据中枢：add → list → clear。
        REQUIRE(data::dataService() != nullptr);
        QVariantMap addArgs;
        addArgs.insert(QStringLiteral("name"), QStringLiteral("t1"));
        const QVariant added = fake.executeCommand(QStringLiteral("data.dataset.add"), addArgs);
        CHECK(added.isValid());
        const QVariant listed = fake.executeCommand(QStringLiteral("data.dataset.list"), {});
        CHECK(listed.toStringList().size() == 1);
        fake.executeCommand(QStringLiteral("data.dataset.clear"), {});
        CHECK(data::dataService()->datasets().ids().isEmpty());

        const auto items =
            workbench::menuRegistry().getMenuItems(workbench::MenuId::menubar(QStringLiteral("ribbon.page.data")));
        CHECK(!items.isEmpty());
    }

    for (const char *id : kDataCommandIds)
    {
        const QString qid = QString::fromLatin1(id);
        CHECK(commands::commandsRegistry().hasHandler(qid) == before[qid]);
    }
    CHECK(data::dataService() == nullptr);
}

TEST_CASE("dataset: 数据表格 provider 识别 dataset:// 资源")
{
    data::DataTableEditorProvider provider;
    workbench::IResourceEditorInput ref{QStringLiteral("dataset://1/imu"),
                                        QStringLiteral("application/x-dataset-table"), QStringLiteral("#1/imu")};
    CHECK(provider.canOpen(ref));
    CHECK(provider.readonly());
    CHECK(!provider.isDirty());

    workbench::IResourceEditorInput other{QStringLiteral("file:///tmp/x.csv"), QString(), QStringLiteral("x.csv")};
    CHECK(!provider.canOpen(other));
}

TEST_CASE("dataset: 两个贡献进入进程级登记表")
{
    const auto infos = workbench::registeredWorkbenchContributions();
    bool hasData = false;
    bool hasTable = false;
    for (const auto &info : infos)
    {
        if (info.id == QStringLiteral("core.data"))
            hasData = true;
        if (info.id == QStringLiteral("core.dataTable"))
            hasTable = true;
    }
    CHECK(hasData);
    CHECK(hasTable);
}
