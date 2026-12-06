// Workbench Contribution 迁移守卫：补回随老 AppContext / Toolbox 机制一起删除的
// 架构级覆盖（原 tests/test_architecture.cpp + tests/e2e/cmd-ext/test_cmd_ext.cpp
// 中仍适用于新机制的断言）。老用例依赖的 App/AppContext/Toolbox 已物理删除，
// 其领域覆盖分别迁到 test_pipeline.cpp / test_dataset_contribution.cpp /
// test_workbench_extensions.cpp；本文件只守迁移后不能丢的三条机制底线：
//   1. 数据中枢三张运行态表按 id 挂上 contrib 注册树，析构自动摘除；
//   2. 静态表 / 有序表的前置校验与冻结语义（贡献点收集完成后不再漂移）；
//   3. 命令重复 id 后注册优先、dispose 精确撤销（cmd-ext 卸载不得留残留）。

#include "doctest/doctest.h"

#include "DataService.h"
#include "DatasetRegistry.h"
#include "DerivedSeriesStore.h"
#include "SourceRegistry.h"
#include "platform/commands/common/commands.h"
#include "registryNode.h"
#include "registryTree.h"
#include "staticTable.h"

#include <QString>

using namespace nextpilot::plotscope;

namespace {

struct GuardEntry
{
    int value = 0;
    bool valid() const { return value > 0; }
};

using GuardStaticTable = workbench::StaticTable<GuardEntry>;

} // namespace

TEST_CASE("migration guard: DataService 运行态表按 id 上树，析构自动摘除")
{
    workbench::RegistryTree &tree = workbench::registryTree();
    CHECK(tree.find(dataset::kDatasetRegistryId) == nullptr);
    CHECK(tree.find(dataset::kSourceRegistryId) == nullptr);
    CHECK(tree.find(context::kDerivedSeriesRegistryId) == nullptr);

    data::DataService service;
    CHECK(tree.find(dataset::kDatasetRegistryId) == &service.datasets());
    CHECK(tree.find(dataset::kSourceRegistryId) == &service.sources());
    CHECK(tree.find(context::kDerivedSeriesRegistryId) == &service.derived());
    CHECK(tree.as<dataset::DatasetRegistry>(dataset::kDatasetRegistryId) == &service.datasets());
    CHECK(tree.as<dataset::DatasetRegistry>(dataset::kSourceRegistryId) == nullptr); // 类型不符不得强转
}

TEST_CASE("migration guard: 静态表拒空 id / 无效条目，重名先到者为准")
{
    GuardStaticTable::reset();
    CHECK(GuardStaticTable::insert(QStringLiteral("ok"), GuardEntry{7}));
    CHECK(!GuardStaticTable::insert(QString(), GuardEntry{1}));
    CHECK(!GuardStaticTable::insert(QStringLiteral("bad"), GuardEntry{0}));
    CHECK(!GuardStaticTable::insert(QStringLiteral("ok"), GuardEntry{9}));
    CHECK(GuardStaticTable::count() == 1);
    const GuardEntry *entry = GuardStaticTable::find(QStringLiteral("ok"));
    REQUIRE(entry != nullptr);
    CHECK(entry->value == 7); // 先到者不被覆盖
    GuardStaticTable::reset();
    CHECK(GuardStaticTable::count() == 0);
}

TEST_CASE("migration guard: 有序表保序 / 拒重 / 冻结后只读")
{
    workbench::OrderedTable<int> table;
    CHECK(table.insert(QStringLiteral("a"), 1));
    CHECK(table.insert(QStringLiteral("b"), 2));
    CHECK(!table.insert(QStringLiteral("a"), 3));
    const auto keys = table.keys();
    REQUIRE(keys.size() == 2);
    CHECK(keys.at(0) == QStringLiteral("a"));
    CHECK(keys.at(1) == QStringLiteral("b"));

    table.freeze();
    CHECK(table.isFrozen());
    CHECK(!table.insert(QStringLiteral("c"), 4));
    CHECK(!table.remove(QStringLiteral("a")));
    CHECK(table.count() == 2);
}

TEST_CASE("migration guard: 命令重复 id 后注册优先，dispose 精确撤销")
{
    auto &registry = commands::commandsRegistry();
    const QString id = QStringLiteral("migration.guard.ping");
    auto first = registry.registerCommand(id, [](const QVariantMap &) { return QVariant(1); });
    auto second = registry.registerCommand(id, [](const QVariantMap &) { return QVariant(2); });
    REQUIRE(first);
    REQUIRE(second);
    CHECK(registry.executeById(id, {}, nullptr).toInt() == 2);

    second->dispose();
    second->dispose(); // 幂等
    CHECK(registry.executeById(id, {}, nullptr).toInt() == 1);
    first->dispose();
    CHECK(registry.executeById(id, {}, nullptr).isValid() == false);
}
