// dataset → ITextModelService 契约验收：
//   1. dataset:/ URI 解析成虚拟文本文档（逻辑行=t,value，snapshot=LOD 投影）；
//   2. 同 URI 共享一份模型，引用计数按借条归还；
//   3. file:/ 外部资源先挂起借条，数据集被打开后 resolve；
//   4. IFileService 只做 scheme 能力探测。

#define DOCTEST_CONFIG_IMPLEMENTATION_IN_DLL
#include "doctest/doctest.h"

#include "DataService.h"
#include "Dataset.h"
#include "DatasetRegistry.h"
#include "DatasetTextModel.h"
#include "DatasetTextModelService.h"
#include "base/common/asyncReference.h"
#include "platform/files/common/files.h"

using namespace nextpilot::plotscope;

namespace {

struct DataHub
{
    DataHub()
    {
        m_service = new data::DataService();
        data::setDataService(m_service);
    }
    ~DataHub()
    {
        data::setDataService(nullptr);
        delete m_service;
    }
    data::DataService *operator->() { return m_service; }

private:
    data::DataService *m_service = nullptr;
};

dataset::Dataset makeFlight()
{
    auto dataset = dataset::Dataset::create(QStringLiteral("flight"), QStringLiteral("csv"));
    dataset.addTable(QStringLiteral("imu"), QVector<double>{0.0, 1.0, 2.0});
    dataset.addF64Column(QStringLiteral("imu"), QStringLiteral("x"), QStringLiteral("m"),
                         QVector<double>{1.0, 2.0, 3.0});
    return dataset;
}

struct FakeFileProvider final : files::IFileSystemProvider
{
    bool stat(const foundation::URI &, files::IStat &out) const override
    {
        out.type = files::FileType::File;
        out.size = 11;
        return true;
    }
};

} // namespace

TEST_CASE("dataset text model: channel URI resolves to virtual text document")
{
    DataHub hub;
    const dataset::DatasetId id = hub->datasets().add(makeFlight());
    dataset::DatasetTextModelService service;

    const auto uri = dataset::makeDatasetResourceUri(QString::number(id), QStringLiteral("imu"), QStringLiteral("x"));
    auto ticket = service.createModelReference(uri);
    REQUIRE(ticket != nullptr);
    // 数据已在内存：deferred 同步 settle，晚订阅的 onDidResolve 立即重放。
    CHECK(ticket->object() != nullptr);

    int resolved = 0;
    bool resolveObjectOk = false; // 回调内只记录值：MSVC 下 CHECK 宏在 lambda 内会生成无法解析的 doctest Result 符号
    auto subscription =
        ticket->onDidResolve()([&](const base::AsyncResolvedEvent<editor::IResolvedTextEditorModel> &event) {
            ++resolved;
            resolveObjectOk = (event.object != nullptr);
        });
    CHECK(resolved == 1);
    CHECK(resolveObjectOk);
    REQUIRE(ticket->object() != nullptr);

    auto *textModel = ticket->object()->textEditorModel();
    REQUIRE(textModel != nullptr);
    CHECK(textModel->uri().scheme() == QStringLiteral("dataset"));
    CHECK(textModel->getLineCount() == 3);
    CHECK(textModel->getLineContent(1) == QStringLiteral("0,1"));
    CHECK(textModel->getLineContent(3) == QStringLiteral("2,3"));
    CHECK(textModel->isReadonly());

    auto snapshot = ticket->object()->createSnapshot();
    REQUIRE(snapshot != nullptr);
    CHECK(snapshot->read().startsWith(QStringLiteral("x,min,max")));
    CHECK_FALSE(snapshot->read().isEmpty());

    subscription->dispose();
    ticket->dispose();
}

TEST_CASE("dataset text model: same URI shares one model until last reference released")
{
    DataHub hub;
    const dataset::DatasetId id = hub->datasets().add(makeFlight());
    dataset::DatasetTextModelService service;
    const auto uri = dataset::makeDatasetResourceUri(QString::number(id), QStringLiteral("imu"), QStringLiteral("x"));

    auto first = service.createModelReference(uri);
    auto second = service.createModelReference(uri);
    REQUIRE(first->object() != nullptr);
    CHECK(second->object() == first->object());

    first->dispose();
    CHECK(second->object() != nullptr);
    CHECK(second->object()->textEditorModel()->getLineCount() == 3);
    second->dispose();
}

TEST_CASE("dataset text model: file URI waits until dataset is opened")
{
    DataHub hub;
    dataset::DatasetTextModelService service;
    const auto uri = foundation::URI::parse(QStringLiteral("file:/tmp/flight.ulg?table=imu&column=x"));

    auto ticket = service.createModelReference(uri);
    REQUIRE(ticket != nullptr);
    CHECK(ticket->object() == nullptr); // ulg 还没打开：借条挂着，不 reject

    int resolved = 0;
    int rejected = 0;
    auto resolveSub =
        ticket->onDidResolve()([&](const base::AsyncResolvedEvent<editor::IResolvedTextEditorModel> &) { ++resolved; });
    auto rejectSub = ticket->onDidReject()([&](const QString &) { ++rejected; });

    hub->datasets().add(makeFlight()); // 用户打开 ulg → 摄取完成 → datasetAdded
    CHECK(resolved == 1);
    CHECK(rejected == 0);
    REQUIRE(ticket->object() != nullptr);
    CHECK(ticket->object()->textEditorModel()->getLineCount() == 3);

    resolveSub->dispose();
    rejectSub->dispose();
    ticket->dispose();
}

TEST_CASE("dataset text model: IFileService probes file scheme capability only")
{
    files::FileService fileService;
    FakeFileProvider provider;
    auto registration = fileService.registerProvider(QStringLiteral("file"), &provider);
    REQUIRE(registration != nullptr);

    dataset::DatasetTextModelService service(&fileService);
    CHECK(service.canHandleResource(foundation::URI::parse(QStringLiteral("file:/tmp/flight.ulg"))));
    CHECK_FALSE(service.canHandleResource(foundation::URI::parse(QStringLiteral("bogus:/x"))));

    files::IStat stat;
    CHECK(fileService.resolve(foundation::URI::parse(QStringLiteral("file:/tmp/flight.ulg")), stat));
    CHECK(stat.size == 11);

    registration->dispose();
}
