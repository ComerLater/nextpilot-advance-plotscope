#include "DatasetTextModelService.h"

#include "DataService.h"
#include "DatasetRegistry.h"
#include "platform/instantiation/common/extensions.h"

#include <QFileInfo>
#include <QHash>
#include <QStringList>
#include <QUuid>

namespace nextpilot::plotscope::dataset {

namespace {

using namespace nextpilot::plotscope;

// 对位基准 createSyntheticDocument：内存文本文档，URI 为 inMemory scheme。
class SyntheticTextModel final : public editor::ITextModel
{
public:
    SyntheticTextModel(foundation::URI uri, const QString &value)
        : m_uri(std::move(uri)), m_lines(value.split(QLatin1Char('\n')))
    {
    }

    const foundation::URI &uri() const override { return m_uri; }
    int getVersionId() const override { return 1; }
    QString getValue() const override { return m_lines.join(QLatin1Char('\n')); }
    std::unique_ptr<editor::ITextSnapshot> createSnapshot() const override
    {
        class Snapshot final : public editor::ITextSnapshot
        {
        public:
            explicit Snapshot(QString text) : m_text(std::move(text)) {}
            QString read() const override { return m_text; }

        private:
            QString m_text;
        };
        return std::make_unique<Snapshot>(getValue());
    }
    int getLineCount() const override { return m_lines.size(); }
    QString getLineContent(int lineNumber) const override
    {
        return lineNumber >= 1 && lineNumber <= m_lines.size() ? m_lines.at(lineNumber - 1) : QString();
    }
    bool isReadonly() const override { return false; }
    foundation::Event<void> onDidChangeContent() const override { return foundation::eventNoneVoid(); }
    foundation::Event<void> onWillDispose() const override { return m_willDispose.event(); }
    void dispose() override { m_willDispose.fire(); }

private:
    foundation::URI m_uri;
    QStringList m_lines;
    foundation::Emitter<void> m_willDispose;
};

QString resolveTableName(const Dataset *dataset, const QString &wanted)
{
    for (const QString &name : dataset->tableNames())
        if (name.compare(wanted, Qt::CaseInsensitive) == 0)
            return name;
    return {};
}

QString resolveColumnName(const Table *table, const QString &wanted)
{
    if (!table)
        return {};
    for (const Column &column : table->columns)
        if (column.name.compare(wanted, Qt::CaseInsensitive) == 0)
            return column.name;
    return {};
}

// 注入优先、空则回退契约访问器（对位 serviceFrom 的双来源语义）。
data::IDataService *resolveDataService(data::IDataService *injected)
{
    return injected ? injected : data::dataService();
}

const Dataset *resolveDataset(const QString &origin, data::IDataService *injected)
{
    auto *service = resolveDataService(injected);
    if (!service)
        return nullptr;
    bool ok = false;
    const DatasetId id = origin.toInt(&ok);
    if (ok)
        return service->datasets().get(id);

    // file:/abs/path/log.ulg → 用文件名（去扩展）匹配摄取后的数据集名。
    QString wanted = origin;
    if (origin.startsWith(QStringLiteral("file:")))
        wanted = QFileInfo(origin.mid(5)).completeBaseName();

    for (DatasetId candidate : service->datasets().ids())
    {
        const Dataset *ds = service->datasets().get(candidate);
        if (ds && ds->name().compare(wanted, Qt::CaseInsensitive) == 0)
            return ds;
    }
    return nullptr;
}

} // namespace

DatasetTextModelService::DatasetTextModelService(files::IFileService *fileService,
                                                 uriIdentity::IUriIdentityService *uriIdentityService,
                                                 data::IDataService *dataService)
    : m_fileService(fileService), m_dataService(dataService)
{
    // 生产路径由服务定位器注入；独立构造（workbench 外）时自持一份实现兜底。
    if (uriIdentityService)
        m_uriIdentity = uriIdentityService;
    else
    {
        m_ownedUriIdentity = std::make_unique<uriIdentity::UriIdentityService>(fileService);
        m_uriIdentity = m_ownedUriIdentity.get();
    }
    m_datasetProvider = std::make_unique<DatasetTextModelContentProvider>(m_dataService);
    m_modelCollection = std::make_unique<DatasetDeferredCollection>(*this);
    m_asyncCollection =
        std::make_unique<base::AsyncReferenceCollection<editor::IResolvedTextEditorModel>>(*m_modelCollection);

    // dataset 通道 + 三种外部资源 scheme 共用同一个内容提供者；外部资源未提供时
    // provideTextContent 返回 null，createReferencedObject 转成挂起借条。
    for (const QString &scheme :
         {QStringLiteral("dataset"), QStringLiteral("file"), QStringLiteral("stream"), QStringLiteral("serial")})
        registerTextModelContentProvider(scheme, m_datasetProvider.get());
}

DatasetTextModelService::~DatasetTextModelService() = default;

bool DatasetTextModelService::canHandleResource(const foundation::URI &resource) const
{
    return m_providers.contains(resource.scheme()) || resource.scheme() == QStringLiteral("inMemory") ||
           (m_fileService && m_fileService->canHandleResource(resource));
}

std::unique_ptr<base::IDisposable>
DatasetTextModelService::registerTextModelContentProvider(const QString &scheme,
                                                          editor::ITextModelContentProvider *provider)
{
    if (scheme.isEmpty() || !provider)
        return nullptr;
    m_providers.insert(scheme, provider);
    const QString captured = scheme;
    return base::toDisposable([this, captured, provider] {
        if (m_providers.value(captured) == provider)
            m_providers.remove(captured);
    });
}

std::unique_ptr<base::IReference<editor::IResolvedTextEditorModel>>
DatasetTextModelService::createModelReference(const foundation::URI &resource)
{
    // 对位 textModelResolverService.ts:249：先规范 URI 再进引用集合。
    const foundation::URI canonical = m_uriIdentity->asCanonicalUri(resource);
    return m_asyncCollection->acquire(canonical.toString().toStdString());
}

std::unique_ptr<base::IReference<editor::IResolvedTextEditorModel>>
DatasetTextModelService::createSyntheticDocument(const QString &value, const QString &languageId)
{
    Q_UNUSED(languageId);
    const QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const foundation::URI canonical = m_uriIdentity->asCanonicalUri(
        foundation::URI(QStringLiteral("inMemory"), {}, QStringLiteral("/synthetic/%1").arg(id)));
    const std::string key = canonical.toString().toStdString();
    m_synthetic.insert(key, value);
    return m_asyncCollection->acquire(key);
}

std::shared_ptr<base::Deferred<editor::IResolvedTextEditorModel>>
DatasetDeferredCollection::createReferencedObject(const std::string &key)
{
    return m_owner.createReferencedObject(key);
}

std::shared_ptr<base::Deferred<editor::IResolvedTextEditorModel>>
DatasetTextModelService::createReferencedObject(const std::string &key)
{
    auto deferred = std::make_shared<base::Deferred<editor::IResolvedTextEditorModel>>();
    const foundation::URI uri = foundation::URI::parse(QString::fromStdString(key));

    std::unique_ptr<editor::ITextModel> model;
    if (m_synthetic.contains(key))
    {
        model = std::make_unique<SyntheticTextModel>(uri, m_synthetic.value(key));
    }
    else
    {
        editor::ITextModelContentProvider *provider = m_providers.value(uri.scheme(), nullptr);
        if (!provider)
        {
            deferred->reject(QStringLiteral("no text model content provider for scheme '%1'").arg(uri.scheme()));
            return deferred;
        }
        model.reset(provider->provideTextContent(uri));
        if (!model)
        {
            // 外部资源（file:/stream:/serial:）还没被打开/摄取：不 reject，挂起借条，
            // 等 DatasetRegistry::datasetAdded 到达后 resolve（对位 Promise 的外部事件完成）。
            const DatasetResource parsed = parseDatasetResource(uri);
            if (parsed.valid && uri.scheme() != QStringLiteral("dataset"))
            {
                m_pending[parsed.origin].append(PendingRequest{uri, parsed.table, parsed.column, deferred});
                ensureWatchingDatasets();
                return deferred;
            }
            deferred->reject(QStringLiteral("cannot resolve resource '%1'").arg(uri.toString()));
            return deferred;
        }
    }

    auto editorModel = std::make_unique<DatasetTextEditorModel>(std::move(model));
    editorModel->resolve();
    deferred->resolve(std::move(editorModel));
    return deferred;
}

void DatasetTextModelService::ensureWatchingDatasets()
{
    if (m_watchingDatasets)
        return;
    auto *service = resolveDataService(m_dataService);
    if (!service)
        return;
    m_watchingDatasets = true;
    m_signalContext = std::make_unique<QObject>();
    m_datasetAddedConnection = QObject::connect(&service->datasets(), &DatasetRegistry::datasetAdded,
                                                m_signalContext.get(), [this](DatasetId id) { resolvePending(id); });
}

void DatasetTextModelService::resolvePending(DatasetId id)
{
    auto *service = resolveDataService(m_dataService);
    if (!service)
        return;
    const Dataset *dataset = service->datasets().get(id);
    if (!dataset)
        return;

    for (auto it = m_pending.begin(); it != m_pending.end();)
    {
        QVector<PendingRequest> remaining;
        for (const PendingRequest &request : it.value())
        {
            auto deferred = request.deferred.lock();
            if (!deferred)
                continue;
            if (resolveDataset(it.key(), service) != dataset)
            {
                remaining.append(request);
                continue;
            }
            auto model = std::make_unique<DatasetChannelTextModel>(*dataset, it.key(), request.table, request.column,
                                                                   request.uri);
            auto editorModel = std::make_unique<DatasetTextEditorModel>(std::move(model));
            editorModel->resolve();
            deferred->resolve(std::move(editorModel));
        }
        if (remaining.isEmpty())
            it = m_pending.erase(it);
        else
        {
            it.value() = remaining;
            ++it;
        }
    }
}

editor::ITextModel *DatasetTextModelContentProvider::provideTextContent(const foundation::URI &resource)
{
    const DatasetResource parsed = parseDatasetResource(resource);
    if (!parsed.valid)
        return nullptr;
    const Dataset *found = resolveDataset(parsed.origin, m_service);
    if (!found)
        return nullptr;
    const QString table = resolveTableName(found, parsed.table);
    const QString column = resolveColumnName(found->table(table), parsed.column);
    if (table.isEmpty() || column.isEmpty())
        return nullptr;
    // Dataset 是共享句柄（QSharedDataPointer），按值持有不复制列数据。
    return new DatasetChannelTextModel(*found, parsed.origin, table, column, resource);
}

} // namespace nextpilot::plotscope::dataset

namespace {

// 对位 VSCode `registerSingleton(IFileService, FileService)`（fileService.ts）。
// 提供 file: 本地 DiskFileSystemProvider，供 ITextModelService 注入做能力探测。
struct FileServiceRegistrar
{
    FileServiceRegistrar() noexcept
    {
        using namespace nextpilot::plotscope;
        instantiation::registerSingleton(files::kFileService,
                                         instantiation::SyncDescriptor<files::IFileService>(
                                             [](const instantiation::ServicesAccessor &) {
                                                 return std::make_unique<files::FileService>().release();
                                             },
                                             true));
    }
};
[[maybe_unused]] const FileServiceRegistrar g_fileServiceRegistered;

// 对位 VSCode `registerSingleton(IUriIdentityService, UriIdentityService)`（uriIdentityService.ts）。
// 消费端（TextModelResolverService）经 accessor.get 注入，不再各自持有实现类值成员。
struct UriIdentityServiceRegistrar
{
    UriIdentityServiceRegistrar() noexcept
    {
        using namespace nextpilot::plotscope;
        instantiation::registerSingleton(uriIdentity::kUriIdentityService,
                                         instantiation::SyncDescriptor<uriIdentity::IUriIdentityService>(
                                             [](const instantiation::ServicesAccessor &accessor) {
                                                 return std::make_unique<uriIdentity::UriIdentityService>(
                                                            accessor.get(files::kFileService))
                                                     .release();
                                             },
                                             true));
    }
};
[[maybe_unused]] const UriIdentityServiceRegistrar g_uriIdentityServiceRegistered;

// 对位 VSCode `registerSingleton(ITextModelService, TextModelResolverService, Delayed)`
// （textModelResolverService.ts:275）。静态注册 TU，构造函数 noexcept 满足 LLVM 23
// 静态初始化检查；实例在 ServiceCollection 装配后首次取用时创建。
struct TextModelServiceRegistrar
{
    TextModelServiceRegistrar() noexcept
    {
        using namespace nextpilot::plotscope;
        instantiation::registerSingleton(editor::kTextModelService,
                                         instantiation::SyncDescriptor<editor::ITextModelService>(
                                             [](const instantiation::ServicesAccessor &accessor) {
                                                 return std::make_unique<dataset::DatasetTextModelService>(
                                                            accessor.get(files::kFileService),
                                                            accessor.get(uriIdentity::kUriIdentityService),
                                                            accessor.get(data::kDataServiceId))
                                                     .release();
                                             },
                                             true));
    }
};
[[maybe_unused]] const TextModelServiceRegistrar g_textModelServiceRegistered;

} // namespace
