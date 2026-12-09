// 业务表领域能力验收（注册树与通用容器机制退役后口径，不依赖产品入口 App/AppContext）：
//   - 三张运行态表是纯 QObject + 自有 Qt 容器，由 DataService 独占持有；
//   - 旧机制曾让它们继承 RegistryNode 挂到进程级 registryTree()（构造即上树、
//     全局可查）——已退役，模块之间改由 IDataService 契约显式传递，不再互相认识；
//   - 领域能力不变：CRUD / 稳定 id / 强类型 get() / 带 key 的增删信号。

#include "Dataset.h"
#include "DatasetTable.h"
#include "DataSource.h"
#include "SourceTable.h"

#include <QCoreApplication>
#include <QVariant>

#include <cstdio>

#include "doctest_compat.h"

using nextpilot::plotscope::dataset::Dataset;
using nextpilot::plotscope::dataset::DatasetTable;
using nextpilot::plotscope::dataset::DataSourceInfo;
using nextpilot::plotscope::dataset::SourceTable;

TEST_CASE("test registry node")
{
    static char _arg0[] = "test";
    static char *_argv[] = {_arg0};
    int _argc = 1;
    QCoreApplication app(_argc, _argv);

    // 真实业务表：纯 QObject + 自有表，不再有"门牌上树"。
    {
        DatasetTable datasets;
        SourceTable sources;

        // --- DatasetTable：add / 游标 / addWithStableId 先到者为准 / remove ---
        CHECK(datasets.count() == 0);
        const auto d1 = datasets.add(Dataset::create(QStringLiteral("ds-a"), QStringLiteral("mem")));
        const auto d2 = datasets.add(Dataset::create(QStringLiteral("ds-b"), QStringLiteral("mem")));
        CHECK(d2 > d1);
        CHECK(datasets.count() == 2);
        CHECK(datasets.keysAsStrings().contains(QString::number(d1)));
        CHECK(datasets.keysAsStrings().contains(QString::number(d2)));

        auto dup = datasets.addWithStableId(Dataset::create(QStringLiteral("dup"), QStringLiteral("mem")), d1);
        CHECK(!dup.ok()); // 已存在 → 拒
        auto stable = datasets.addWithStableId(Dataset::create(QStringLiteral("stable"), QStringLiteral("mem")), 42);
        CHECK(stable.ok() && stable.value() == 42);
        CHECK(datasets.add(Dataset::create(QStringLiteral("auto"), QStringLiteral("mem"))) == 43); // 游标跟上
        CHECK(datasets.remove(42));
        CHECK(datasets.get(42) == nullptr);

        // --- 强类型查表出口：get(id) 命中真实条目，非法 id 不猜 ---
        const Dataset *ds = datasets.get(d1);
        CHECK(ds != nullptr);
        CHECK(ds->name() == QStringLiteral("ds-a"));
        CHECK(datasets.get(9999) == nullptr);

        // --- SourceTable：int id 空间，强类型 get() 取 ---
        CHECK(sources.count() == 0);
        const int s1 = sources.add(DataSourceInfo{});
        CHECK(sources.count() == 1);
        CHECK(sources.get(s1) != nullptr);

        // --- onDidChange 信号带 id：增删各自发一条（对位 VSCode model 事件）---
        int added = 0, removed = 0;
        nextpilot::plotscope::dataset::DatasetId lastId = -1;
        QObject::connect(&datasets, &DatasetTable::datasetAdded, [&](nextpilot::plotscope::dataset::DatasetId id) {
            ++added;
            lastId = id;
        });
        QObject::connect(&datasets, &DatasetTable::datasetRemoved, [&](nextpilot::plotscope::dataset::DatasetId id) {
            ++removed;
            lastId = id;
        });
        const auto d9 = datasets.add(Dataset::create(QStringLiteral("ds-9"), QStringLiteral("mem")));
        CHECK(added == 1);
        CHECK(lastId == d9);
        CHECK(datasets.remove(d9));
        CHECK(removed == 1);
        CHECK(lastId == d9);

        // 表清空后仍是有效对象（空表可继续用，不依赖"节点在树上"）。
        datasets.clear();
        CHECK(datasets.count() == 0);
        const auto dAfter = datasets.add(Dataset::create(QStringLiteral("after-clear"), QStringLiteral("mem")));
        CHECK(datasets.get(dAfter) != nullptr);
    }

    std::printf("OK ps_test_registry_node\n");
}
