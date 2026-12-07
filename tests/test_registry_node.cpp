// Registry 机制验收（重构后口径，不依赖产品入口 App/AppContext）：
//   - RegistryNode：字符串 id（无 RegistryKind）、area 缺省 builtin、getRaw/get<T> 取条目出口
//   - Registry：contrib 层公共注册中心，节点构造即挂载、析构自动摘除、(id, area) 唯一
//   - 业务表：表是业务类的成员（OrderedTable），节点只当门牌；增删仍发统一信号

#include "RegistryTree.h"
#include "RegistryNode.h"

#include "Dataset.h"
#include "DatasetRegistry.h"
#include "DataSource.h"
#include "SourceRegistry.h"

#include <QCoreApplication>
#include <QVariant>

#include <cstdio>

using nextpilot::plotscope::dataset::Dataset;
using nextpilot::plotscope::dataset::DatasetRegistry;
using nextpilot::plotscope::dataset::DataSourceInfo;
using nextpilot::plotscope::dataset::SourceRegistry;
using nextpilot::plotscope::workbench::kDefaultRegistryArea;
using nextpilot::plotscope::workbench::RegistryNode;
using nextpilot::plotscope::workbench::registryTree;
using nextpilot::plotscope::workbench::RegistryTree;

#define CHECK(cond)                                                                                                    \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(cond))                                                                                                   \
        {                                                                                                              \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                                       \
            return 1;                                                                                                  \
        }                                                                                                              \
    } while (0)

namespace {

// 测试用最小节点：验证机制本身（不挂任何表）。
class MockNode : public RegistryNode
{
public:
    MockNode(const char *id, const QString &name, const char *area = kDefaultRegistryArea)
        : RegistryNode(id, name, QString::fromLatin1(area))
    {
    }

    int count() const override { return 0; }
    QStringList keysAsStrings() const override { return {}; }

    void fireAdded(const QString &key) { Q_EMIT objectAdded(QVariant(key)); }
    void fireRemoved(const QString &key) { Q_EMIT objectRemoved(QVariant(key)); }

protected:
    const nextpilot::plotscope::workbench::EntryBase *getRaw(const QString &) const override { return nullptr; }
};

} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    // ===== 1. 注册中心机制 =====
    {
        registryTree().clear();
        CHECK(registryTree().nodes().isEmpty());
        CHECK(registryTree().find("dataset") == nullptr);

        MockNode a("dataset", QStringLiteral("数据集"));
        MockNode b("dataset", QStringLiteral("数据集B"), "mod.data"); // 同 id、另一 area
        CHECK(registryTree().nodes().size() == 2);
        CHECK(registryTree().find("dataset") == &a); // 缺省 area = builtin
        CHECK(registryTree().find("dataset", "builtin") == &a);
        CHECK(registryTree().find("dataset", "mod.data") == &b);
        CHECK(registryTree().find("dataset", "no.such.area") == nullptr);
        CHECK(registryTree().findAll(QStringLiteral("dataset")).size() == 2);
        // 显示名不参与定位：两轴是 (id, area)，name 只给人看。
        CHECK(registryTree().find(QStringLiteral("dataset"), QStringLiteral("数据集B")) == nullptr);

        // 同 (id, area) 撞车：attach 被拒，树上不多出歧义节点。
        {
            MockNode dup("dataset", QStringLiteral("重复内置"), "builtin");
            CHECK(registryTree().nodes().size() == 2);
            CHECK(registryTree().find("dataset") == &a); // 先到者为准
        }

        // 析构自动摘除。
        {
            MockNode scoped("ui-slot", QStringLiteral("临时"));
            CHECK(registryTree().nodes().size() == 3);
            CHECK(registryTree().find("ui-slot") == &scoped);
        }
        CHECK(registryTree().nodes().size() == 2);
        CHECK(registryTree().find("ui-slot") == nullptr);

        // 用例隔离：resetForTests() 摘净，上一段的节点不再可见。
        registryTree().clear();
        CHECK(registryTree().nodes().isEmpty());
    }

    // ===== 2. 真实业务表：节点只是门牌，表在类里 =====
    {
        DatasetRegistry datasets;
        SourceRegistry sources;
        CHECK(registryTree().nodes().size() == 2);
        CHECK(registryTree().as<DatasetRegistry>(nextpilot::plotscope::dataset::kDatasetRegistryId) == &datasets);
        CHECK(registryTree().as<SourceRegistry>(nextpilot::plotscope::dataset::kSourceRegistryId) == &sources);
        // 取错类型的强转失败返回 nullptr，不猜。
        CHECK(registryTree().as<SourceRegistry>(nextpilot::plotscope::dataset::kDatasetRegistryId) == nullptr);
        // 两表 id 不同，各查各的。
        CHECK(datasets.id() == QString(nextpilot::plotscope::dataset::kDatasetRegistryId));
        CHECK(sources.id() == QString(nextpilot::plotscope::dataset::kSourceRegistryId));
        CHECK(datasets.id() != sources.id());

        // --- DatasetRegistry：add / 游标 / addWithStableId 先到者为准 / remove ---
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

        // --- 统一取条目出口：get<T>() 走 getRaw + dynamic_cast，非法 key 不猜 ---
        const Dataset *ds = datasets.get<Dataset>(QString::number(d1));
        CHECK(ds != nullptr);
        CHECK(ds->name() == QStringLiteral("ds-a"));
        CHECK(datasets.get<Dataset>(QStringLiteral("not-a-number")) == nullptr);
        CHECK(datasets.get<Dataset>(QString::number(9999)) == nullptr);

        // --- SourceRegistry：不同 key 空间（int id）同样经 get<T>() 取 ---
        CHECK(sources.count() == 0);
        const int s1 = sources.add(DataSourceInfo{});
        CHECK(sources.count() == 1);
        CHECK(sources.get<DataSourceInfo>(QString::number(s1)) != nullptr);
        CHECK(sources.get<Dataset>(QString::number(s1)) == nullptr); // 类型不符：不猜

        // --- 统一信号带 key：增删各自发一条 ---
        int added = 0, removed = 0;
        QString lastKey;
        QObject::connect(&datasets, &RegistryNode::objectAdded, [&](QVariant k) {
            ++added;
            lastKey = k.toString();
        });
        QObject::connect(&datasets, &RegistryNode::objectRemoved, [&](QVariant k) {
            ++removed;
            lastKey = k.toString();
        });
        const auto d9 = datasets.add(Dataset::create(QStringLiteral("ds-9"), QStringLiteral("mem")));
        CHECK(added == 1);
        CHECK(lastKey == QString::number(d9));
        CHECK(datasets.remove(d9));
        CHECK(removed == 1);
        CHECK(lastKey == QString::number(d9));

        // 表清空后节点仍在树上（空表不是空树，诊断要能看到它）。
        datasets.clear();
        CHECK(datasets.count() == 0);
        CHECK(registryTree().find(nextpilot::plotscope::dataset::kDatasetRegistryId) == &datasets);
    }

    std::printf("OK ps_test_registry_node\n");
    return 0;
}
