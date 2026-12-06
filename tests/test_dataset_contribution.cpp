// dataset 工作台贡献验收（doctest）：
//   1. 进程级数据中枢可读写入数据集（Rust kernel 门面 + DatasetRegistry）；
//   2. DataContribution 按 VSCode 机制注册命令与 Ribbon，dispose 精确撤销；
//   3. 数据表格 customEditor provider 识别 dataset:/ 资源；
//   4. 两个贡献经 registerWorkbenchContribution2 进入进程级登记表。

#include "doctest/doctest.h"

#include "DataContribution.h"
#include "DataService.h"
#include "DataTableEditorProvider.h"
#include "DataTableModel.h"
#include "Dataset.h"
#include "DatasetRegistry.h"
#include "platform/actions/common/actions.h"
#include "platform/commands/common/commands.h"
#include "platform/instantiation/common/instantiation.h"
#include "workbench/common/contributions.h"

#include <QApplication>
#include <QTableView>
#include <QUrl>
#include <QVariant>
#include <QVariantMap>
#include <QWidget>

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

TEST_CASE("dataset: 数据表格 provider 识别 dataset:/ 资源")
{
    data::DataTableEditorProvider provider;
    workbench::IResourceEditorInput ref{QStringLiteral("dataset:/1/imu"), QStringLiteral("application/x-dataset-table"),
                                        QStringLiteral("#1/imu")};
    CHECK(provider.canOpen(ref));
    CHECK(provider.readonly());
    CHECK(!provider.isDirty());

    workbench::IResourceEditorInput other{QStringLiteral("file:///tmp/x.csv"), QString(), QStringLiteral("x.csv")};
    CHECK(!provider.canOpen(other));

    // 表名含 URI 保留字符时生成端编码，url.path() 解码回原名，provider 仍能识别。
    const QString special = QStringLiteral("a#b?c");
    const QString encoded = QStringLiteral("dataset:/1/") + QString::fromLatin1(QUrl::toPercentEncoding(special));
    workbench::IResourceEditorInput escaped{encoded, QStringLiteral("application/x-dataset-table"), special};
    CHECK(provider.canOpen(escaped));
    CHECK(QUrl(encoded).path() == QStringLiteral("/1/") + special);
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

TEST_CASE("dataset: 真实 CSV 经 data.load 摄取链落库")
{
    using namespace nextpilot::plotscope;
    data::DataService service;
    data::setDataService(&service);

    const QString fixture = QString::fromUtf8(PS_TEST_FIXTURE_DIR) + QStringLiteral("/demo_flight.csv");
    const auto loaded = service.orchestrator().openFile(fixture, QStringList{QStringLiteral("csv")});
    REQUIRE(loaded.ok());

    const auto *ds = service.datasets().get(loaded.value());
    REQUIRE(ds != nullptr);
    CHECK_FALSE(ds->tableNames().isEmpty());
    // 至少一张表有行与列——证明真的把字节解析成了 typed 数据，不是空壳。
    bool hasData = false;
    for (const QString &table : ds->tableNames())
    {
        const auto *t = ds->table(table);
        if (t && t->rows > 0 && !t->columns.isEmpty())
        {
            hasData = true;
            break;
        }
    }
    CHECK(hasData);

    data::setDataService(nullptr);
}

TEST_CASE("dataset: 表格编辑器渲染真实数据且 clear 后不悬垂")
{
    // 本用例创建 QWidget，需 QApplication（共享 doctest main 不建）；局部构造一次。
    // 进程内显式设 offscreen：不依赖 ctest/调用方的环境注入（headless CI 无 DISPLAY）。
    qputenv("QT_QPA_PLATFORM", "offscreen");
    static int argc = 1;
    static char arg0[] = "dataset_contribution_test";
    static char *argv[] = {arg0};
    QApplication app(argc, argv);

    using namespace nextpilot::plotscope;
    data::DataService service;
    data::setDataService(&service);

    const QString fixture = QString::fromUtf8(PS_TEST_FIXTURE_DIR) + QStringLiteral("/demo_flight.csv");
    const auto loaded = service.orchestrator().openFile(fixture, QStringList{QStringLiteral("csv")});
    REQUIRE(loaded.ok());
    const auto *ds = service.datasets().get(loaded.value());
    REQUIRE(ds != nullptr);
    REQUIRE_FALSE(ds->tableNames().isEmpty());
    const QString table = ds->tableNames().first();

    data::DataTableEditorProvider provider;
    workbench::IResourceEditorInput ref{QStringLiteral("dataset:/%1/%2").arg(loaded.value()).arg(table),
                                        QStringLiteral("application/x-dataset-table"), QStringLiteral("t")};
    QWidget *editor = provider.createEditor(ref, nullptr);
    REQUIRE(editor != nullptr);
    auto *view = qobject_cast<QTableView *>(editor);
    REQUIRE(view != nullptr);
    auto *model = qobject_cast<data::DataTableModel *>(view->model());
    REQUIRE(model != nullptr);
    CHECK(model->rowCount() > 0); // 真实数据已渲染进模型

    // 悬垂指针回归：清空 registry 后模型必须解绑（rowCount 归零），不得 UAF。
    service.datasets().clear();
    CHECK(model->rowCount() == 0);

    delete editor;
    data::setDataService(nullptr);
}

TEST_CASE("dataset: 多 DataContribution 实例并存 dispose 不互踩全局中枢")
{
    using namespace nextpilot::plotscope;
    FakeCommandService fake;
    auto collection = std::make_shared<ServiceCollection>();
    collection->set(workbench::Extensions::CommandService, static_cast<commands::ICommandService *>(&fake));
    InstantiationService instantiation(collection);
    const auto accessor = instantiation.accessor();
    fake.services = accessor;
    commands::ICommandService *cmd = accessor.get(workbench::Extensions::CommandService);
    REQUIRE(cmd != nullptr);

    // statusbar/editor 未注入：贡献对空服务有防护，不阻断中枢生命周期测试。
    auto first = std::make_unique<contrib::data::DataContribution>(accessor);
    auto *firstService = data::dataService();
    REQUIRE(firstService != nullptr);

    auto second = std::make_unique<contrib::data::DataContribution>(accessor);
    CHECK(data::dataService() != firstService); // 后构造者持有全局指针

    // 先销毁早期实例：全局仍指向后构造者，不受影响。
    first->dispose();
    CHECK(data::dataService() != nullptr);

    second->dispose();
    CHECK(data::dataService() == nullptr);
}

TEST_CASE("dataset: 后构造贡献先 dispose 时全局回退到早期存活实例")
{
    using namespace nextpilot::plotscope;
    FakeCommandService fake;
    auto collection = std::make_shared<ServiceCollection>();
    collection->set(workbench::Extensions::CommandService, static_cast<commands::ICommandService *>(&fake));
    InstantiationService instantiation(collection);
    const auto accessor = instantiation.accessor();
    fake.services = accessor;

    auto first = std::make_unique<contrib::data::DataContribution>(accessor);
    auto *firstService = data::dataService();
    REQUIRE(firstService != nullptr);

    auto second = std::make_unique<contrib::data::DataContribution>(accessor);
    auto *secondService = data::dataService();
    REQUIRE(secondService != firstService);

    // 持有全局指针的后构造者先销毁：应回退到仍存活的 first，而非置空。
    second->dispose();
    CHECK(data::dataService() == firstService);

    first->dispose();
    CHECK(data::dataService() == nullptr);
}
