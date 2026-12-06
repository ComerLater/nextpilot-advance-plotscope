// dataset 工作台贡献验收（doctest）：
//   1. 进程级数据中枢可读写入数据集（Rust kernel 门面 + DatasetRegistry）；
//   2. DataContribution 按 VSCode 机制注册命令与 Ribbon，dispose 精确撤销；
//   3. 数据表格 customEditor provider 识别 dataset:/ 资源；
//   4. 两个贡献经 registerWorkbenchContribution2 进入进程级登记表。

#include "doctest/doctest.h"

#include "DataContribution.h"
#include "DataExplorerContribution.h"
#include "DataService.h"
#include "DataTableEditorProvider.h"
#include "DataTableModel.h"
#include "Dataset.h"
#include "DatasetRegistry.h"
#include "SourceRegistry.h"
#include "platform/actions/common/actions.h"
#include "platform/commands/common/commands.h"
#include "platform/instantiation/common/instantiation.h"
#include "workbench/common/contributions.h"
#include "workbench/common/views.h"
#include "workbench/services/editor/common/editorService.h"
#include "workbench/services/lifecycle/common/lifecycle.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QTableView>
#include <QTreeWidget>
#include <QUrl>
#include <QVariant>
#include <QVariantMap>
#include <QWidget>

#include <algorithm>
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

TEST_CASE("dataset: UI 视图/加载贡献在 BlockRestore 阶段注册（EditorService 就位后）")
{
    using namespace nextpilot::plotscope;
    // 回归守卫：DataExplorer/DataLoad 构造需 EditorService（build() 内才入 serviceCollection）。
    // 若退回 BlockStartup（Starting，build 之前），构造会拿到 null 而 rollback，
    // 表现为左侧数据源树/活动栏图标不出现，且 --contributions 仍显示 id 已登记（静态登记≠构造成功）。
    const QList<workbench::WorkbenchContributionInfo> infos = workbench::registeredWorkbenchContributions();
    for (const QString &id : {QStringLiteral("core.dataExplorer"), QStringLiteral("core.dataLoad")})
    {
        const auto it = std::find_if(infos.cbegin(), infos.cend(),
                                     [&id](const workbench::WorkbenchContributionInfo &info) { return info.id == id; });
        REQUIRE_MESSAGE(it != infos.cend(), "contribution not registered: ", id.toStdString());
        CHECK_MESSAGE(it->phase == workbench::WorkbenchPhase::BlockRestore, id.toStdString(),
                      " must register at BlockRestore");
    }
}

TEST_CASE("dataset: 数据源树渲染出 source 行与列节点（数据源不丢失）")
{
    // 回归守卫：老 DataManagerPanel 的"数据源树"（源→表→列）曾在新贡献里退化成只列
    // datasets 的两级树，左侧数据源条全丢。本用例真实构造视图 widget，断言数据源与列
    // 都渲染出来——堵住"删掉数据源功能测试仍全绿"的漏洞。
    qputenv("QT_QPA_PLATFORM", "offscreen");
    static int argc = 1;
    static char arg0[] = "dataset_contribution_test";
    static char *argv[] = {arg0};
    QApplication app(argc, argv);

    using namespace nextpilot::plotscope;
    data::DataService service;
    data::setDataService(&service);

    // 一张含列的表 → 一个数据集 → 挂到一个数据源。
    auto ds = dataset::Dataset::create(QStringLiteral("flight"), QStringLiteral("csv"));
    ds.addTable(QStringLiteral("imu"), QVector<double>{0.0, 1.0, 2.0});
    ds.addF64Column(QStringLiteral("imu"), QStringLiteral("roll"), QStringLiteral("deg"),
                    QVector<double>{1.0, 2.0, 3.0});
    const dataset::DatasetId dsId = service.datasets().add(std::move(ds));

    dataset::DataSourceInfo info;
    info.name = QStringLiteral("demo_flight.csv");
    info.origin = QStringLiteral("/tmp/demo_flight.csv");
    info.kind = dataset::SourceKind::File;
    info.state = dataset::SourceState::Closed;
    info.datasetIds.append(dsId);
    const int sourceId = service.sources().add(info);
    REQUIRE(sourceId >= 0);

    // 真实构造数据源树（editors 可空：本用例不双击开表）。
    std::unique_ptr<QWidget> tree(contrib::data::createDataSourceTree(nullptr, nullptr));
    REQUIRE(tree != nullptr);
    auto *view = tree->findChild<QTreeWidget *>(QStringLiteral("dataSourceTree"));
    REQUIRE(view != nullptr);

    // 顶层：一个数据源行，文字含源名 + 状态摘要。
    REQUIRE(view->topLevelItemCount() == 1);
    QTreeWidgetItem *src = view->topLevelItem(0);
    CHECK(src->text(0).contains(QStringLiteral("demo_flight.csv")));
    CHECK(src->text(0).contains(QStringLiteral("已加载")));
    CHECK(src->data(0, Qt::UserRole + 4).toInt() == sourceId); // kRoleSourceId

    // 单表源：dataset/表节点在 UI 透明化，列直接挂源下；列节点可拖拽。
    bool hasColumn = false;
    for (int i = 0; i < src->childCount(); ++i)
    {
        QTreeWidgetItem *child = src->child(i);
        if (child->text(0) == QStringLiteral("roll"))
        {
            hasColumn = true;
            CHECK((child->flags() & Qt::ItemIsDragEnabled) != Qt::ItemFlags());
        }
    }
    CHECK_MESSAGE(hasColumn, "source tree must render channel columns under the source row");

    // 移除数据源后树实时清空（sourceRemoved 信号 → rebuildTree）。
    service.sources().remove(sourceId);
    CHECK(view->topLevelItemCount() == 0);

    tree.reset();
    data::setDataService(nullptr);
}

TEST_CASE("dataset: 数据源树无源时展示空态而非空白树")
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    static int argc = 1;
    static char arg0[] = "dataset_contribution_test";
    static char *argv[] = {arg0};
    QApplication app(argc, argv);

    using namespace nextpilot::plotscope;
    data::DataService service;
    data::setDataService(&service);

    std::unique_ptr<QWidget> tree(contrib::data::createDataSourceTree(nullptr, nullptr));
    REQUIRE(tree != nullptr);
    auto *view = tree->findChild<QTreeWidget *>(QStringLiteral("dataSourceTree"));
    auto *empty = tree->findChild<QWidget *>(QStringLiteral("dataEmptyState"));
    REQUIRE(view != nullptr);
    REQUIRE(empty != nullptr);
    CHECK(view->topLevelItemCount() == 0);
    CHECK(empty->isVisibleTo(tree.get()));

    tree.reset();
    data::setDataService(nullptr);
}

namespace {
// 数据源命令测试用最小 EditorService fake：命令执行不依赖真实编辑器，只需非空指针让贡献构造不 rollback。
class StubEditorService final : public workbench::IEditorService
{
public:
    QList<workbench::IWebviewEditor> customEditors() const override { return {}; }
    QString editorViewTypeFor(const workbench::IResourceEditorInput &) const override { return {}; }
    workbench::CustomTextEditorProvider *providerFor(const QString &) const override { return nullptr; }
    QWidget *openEditor(const QString &, const workbench::IResourceEditorInput &) override { return nullptr; }
    bool save(const workbench::EditorInputPtr &) override { return false; }
    workbench::EditorInputPtr saveAs(const workbench::EditorInputPtr &,
                                     const workbench::IResourceEditorInput &) override
    {
        return nullptr;
    }
};
} // namespace

TEST_CASE("dataset: 数据源操作命令真执行（暂停/恢复/重命名/移除）而非 no-op")
{
    // 回归守卫：widget 右键菜单/行内按钮调用的 data.pause/resume/rename/remove 命令
    // 必须真改数据源状态。曾一度只有 UI 无注册（0 注册点），按钮点了没反应。
    qputenv("QT_QPA_PLATFORM", "offscreen");
    static int argc = 1;
    static char arg0[] = "dataset_contribution_test";
    static char *argv[] = {arg0};
    QApplication app(argc, argv);

    using namespace nextpilot::plotscope;
    FakeCommandService fake;
    workbench::ViewProviderService providers;
    StubEditorService editors;
    auto collection = std::make_shared<ServiceCollection>();
    collection->set(workbench::Extensions::CommandService, static_cast<commands::ICommandService *>(&fake));
    collection->set(workbench::Extensions::ViewProviderService, &providers);
    collection->set(workbench::Extensions::EditorService, static_cast<workbench::IEditorService *>(&editors));
    InstantiationService instantiation(collection);
    const auto accessor = instantiation.accessor();
    fake.services = accessor;

    data::DataService service;
    data::setDataService(&service);

    dataset::DataSourceInfo info;
    info.name = QStringLiteral("log.csv");
    info.origin = QStringLiteral("/tmp/log.csv");
    info.kind = dataset::SourceKind::Live;
    info.state = dataset::SourceState::Streaming;
    const int id = service.sources().add(info);
    REQUIRE(id >= 0);

    // 构造贡献 → 注册数据命令。
    auto contribution = std::make_unique<contrib::data::DataExplorerContribution>(accessor);

    auto run = [&](const QString &cmd, const QVariantMap &args) {
        const auto c = commands::commandsRegistry().getCommand(cmd);
        REQUIRE_MESSAGE(c.has_value(), "command not registered: ", cmd.toStdString());
        return c->handler(accessor, args);
    };

    // data.pause → 状态变 Paused。
    CHECK(run(QStringLiteral("data.pause"), {{QStringLiteral("id"), id}}).toBool());
    CHECK(service.sources().get(id)->state == dataset::SourceState::Paused);
    // data.resume → 状态变 Streaming。
    CHECK(run(QStringLiteral("data.resume"), {{QStringLiteral("id"), id}}).toBool());
    CHECK(service.sources().get(id)->state == dataset::SourceState::Streaming);
    // data.source.rename → 显示名改变。
    CHECK(run(QStringLiteral("data.source.rename"),
              {{QStringLiteral("id"), id}, {QStringLiteral("name"), QStringLiteral("renamed.csv")}})
              .toBool());
    CHECK(service.sources().get(id)->name == QStringLiteral("renamed.csv"));
    // data.remove → 源消失。
    CHECK(run(QStringLiteral("data.remove"), {{QStringLiteral("id"), id}}).toBool());
    CHECK(service.sources().get(id) == nullptr);
    CHECK(service.sources().count() == 0);

    contribution->dispose();
    data::setDataService(nullptr);
}

TEST_CASE("dataset: data.export.csv 真导出文件内容而非 no-op")
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    static int argc = 1;
    static char arg0[] = "dataset_contribution_test";
    static char *argv[] = {arg0};
    QApplication app(argc, argv);

    using namespace nextpilot::plotscope;
    FakeCommandService fake;
    workbench::ViewProviderService providers;
    StubEditorService editors;
    auto collection = std::make_shared<ServiceCollection>();
    collection->set(workbench::Extensions::CommandService, static_cast<commands::ICommandService *>(&fake));
    collection->set(workbench::Extensions::ViewProviderService, &providers);
    collection->set(workbench::Extensions::EditorService, static_cast<workbench::IEditorService *>(&editors));
    InstantiationService instantiation(collection);
    const auto accessor = instantiation.accessor();
    fake.services = accessor;

    data::DataService service;
    data::setDataService(&service);
    auto ds = dataset::Dataset::create(QStringLiteral("flight"), QStringLiteral("csv"));
    ds.addTable(QStringLiteral("imu"), QVector<double>{0.0, 1.0});
    ds.addF64Column(QStringLiteral("imu"), QStringLiteral("roll"), QStringLiteral("deg"), QVector<double>{1.5, 2.5});
    const dataset::DatasetId dsId = service.datasets().add(std::move(ds));
    auto contribution = std::make_unique<contrib::data::DataExplorerContribution>(accessor);

    const QString dir = QDir::tempPath() + QStringLiteral("/ps_export_test");
    QDir().mkpath(dir);
    QVariantMap args;
    args.insert(QStringLiteral("id"), static_cast<int>(dsId));
    args.insert(QStringLiteral("dir"), dir);
    const auto cmd = commands::commandsRegistry().getCommand(QStringLiteral("data.export.csv"));
    REQUIRE(cmd.has_value());
    const QVariant result = cmd->handler(accessor, args);
    CHECK(result.toInt() >= 1); // 至少导出 1 张表

    const QString csvPath = dir + QStringLiteral("/%1_imu.csv").arg(dsId);
    QFile f(csvPath);
    REQUIRE(f.open(QIODevice::ReadOnly | QIODevice::Text));
    const QByteArray content = f.readAll();
    f.close();
    CHECK(content.contains("time"));
    CHECK(content.contains("roll"));
    CHECK(content.contains("1.5"));
    CHECK(content.contains("2.5"));
    QFile::remove(csvPath);
    QDir().rmdir(dir);

    contribution->dispose();
    data::setDataService(nullptr);
}
