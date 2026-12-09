#pragma once

// VSCode ITextModelService 的 dataset 实现（对位 TextModelResolverService）。
// 内部复用 minimal 的 AsyncReferenceCollection：按 canonical URI 共享一份 Deferred，
// 借条的 onDidResolve/onDidReject 对应 Promise 的两条终态路径。
// 内容来源按 scheme 由 ITextModelContentProvider 注入：dataset scheme 的 provider 由
// 本文件给出，file/untitled 等可由其他贡献注册，minimal 侧零业务依赖。

#include "DatasetTextModel.h"

#include "base/common/asyncReference.h"
#include "editor/common/services/resolverService.h"
#include "platform/files/common/files.h"
#include "platform/uriIdentity/common/uriIdentity.h"

#include <QHash>
#include <QMetaObject>
#include <QObject>
#include <QVector>

#include <memory>
#include <string>

namespace nextpilot::plotscope {
namespace data {
class IDataService; // 前向声明：避免头文件引入 data 实现头
}
} // namespace nextpilot::plotscope

namespace nextpilot::plotscope::dataset {

// dataset scheme 内容提供者：从构造注入的数据领域服务找数据集，产出虚拟文本文档。
class DatasetTextModelContentProvider final : public editor::ITextModelContentProvider
{
public:
    using DataService = nextpilot::plotscope::data::IDataService;
    explicit DatasetTextModelContentProvider(DataService *service = nullptr) : m_service(service) {}
    editor::ITextModel *provideTextContent(const foundation::URI &resource) override;

private:
    DataService *m_service = nullptr;
};

class DatasetTextModelService;

// 对位基准 TextModelResolverService.resourceModelCollection（textModelResolverService.ts:228）：
// ReferenceCollection<Promise<IResolvedTextEditorModel>>，按 canonical URI 共享 Deferred。
class DatasetDeferredCollection final
    : public base::ReferenceCollection<base::Deferred<editor::IResolvedTextEditorModel>>
{
public:
    explicit DatasetDeferredCollection(DatasetTextModelService &owner) : m_owner(owner) {}

protected:
    std::shared_ptr<base::Deferred<editor::IResolvedTextEditorModel>>
    createReferencedObject(const std::string &key) override;
    // 对位基准 ReferenceCollection.destroyReferencedObject：Deferred 由 shared_ptr 持有，
    // 末份 dispose 后随引用计数归零销毁，无需显式析构动作。
    void destroyReferencedObject(const std::string &, base::Deferred<editor::IResolvedTextEditorModel> &) override {}

private:
    DatasetTextModelService &m_owner;
};

class DatasetTextModelService final : public editor::ITextModelService
{
public:
    // fileService 只对 file:/ 方案做能力探测（对位 TextModelResolverService 注入 @IFileService）；
    // 大文件绝不通过 IFileService::readFile 全量进 C++，摄取仍走 Rust。
    // uriIdentityService 对位 TextModelResolverService 注入 @IUriIdentityService；
    // 默认空时自持一份实现，兼容 workbench 外的独立测试构造。
    explicit DatasetTextModelService(files::IFileService *fileService = nullptr,
                                     uriIdentity::IUriIdentityService *uriIdentityService = nullptr,
                                     nextpilot::plotscope::data::IDataService *dataService = nullptr);
    ~DatasetTextModelService() override;

    std::unique_ptr<base::IReference<editor::IResolvedTextEditorModel>>
    createModelReference(const foundation::URI &resource) override;
    std::unique_ptr<base::IReference<editor::IResolvedTextEditorModel>>
    createSyntheticDocument(const QString &value, const QString &languageId) override;
    std::unique_ptr<base::IDisposable>
    registerTextModelContentProvider(const QString &scheme, editor::ITextModelContentProvider *provider) override;
    bool canHandleResource(const foundation::URI &resource) const override;

    // 对位基准 TextModelResolverService 的 createReferencedObject 钩子：由
    // DatasetDeferredCollection 回调。按 key（canonical URI）产出共享 Deferred。
    std::shared_ptr<base::Deferred<editor::IResolvedTextEditorModel>> createReferencedObject(const std::string &key);

private:
    // 数据集被打开/摄取完成后，唤醒挂起在该 origin 上的借条。
    void ensureWatchingDatasets();
    void resolvePending(dataset::DatasetId id);

    QHash<QString, editor::ITextModelContentProvider *> m_providers;
    QHash<std::string, QString> m_synthetic;
    // 资源还没被打开/摄取时的挂起借条：key=origin（文件路径/流 id/串口名）。
    struct PendingRequest
    {
        foundation::URI uri;
        QString table;
        QString column;
        std::weak_ptr<base::Deferred<editor::IResolvedTextEditorModel>> deferred;
    };
    QHash<QString, QVector<PendingRequest>> m_pending;
    files::IFileService *m_fileService = nullptr;
    // 数据领域服务：生产由 accessor 注入，空则回退契约访问器（独立测试兼容）。
    nextpilot::plotscope::data::IDataService *m_dataService = nullptr;
    std::unique_ptr<QObject> m_signalContext;
    QMetaObject::Connection m_datasetAddedConnection;
    bool m_watchingDatasets = false;
    // 经服务定位器注入的 IUriIdentityService；独立构造时自持的实现兜底。
    std::unique_ptr<uriIdentity::IUriIdentityService> m_ownedUriIdentity;
    uriIdentity::IUriIdentityService *m_uriIdentity = nullptr;
    std::unique_ptr<DatasetTextModelContentProvider> m_datasetProvider;
    // 对位基准 resourceModelCollection + asyncModelCollection 两成员的组合关系。
    std::unique_ptr<DatasetDeferredCollection> m_modelCollection;
    std::unique_ptr<base::AsyncReferenceCollection<editor::IResolvedTextEditorModel>> m_asyncCollection;
};

} // namespace nextpilot::plotscope::dataset
