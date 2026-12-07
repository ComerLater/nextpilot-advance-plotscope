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

namespace nextpilot::plotscope::dataset {

// dataset scheme 内容提供者：从进程级 DataService 找数据集，产出虚拟文本文档。
class DatasetTextModelContentProvider final : public editor::ITextModelContentProvider
{
public:
    editor::ITextModel *provideTextContent(const foundation::URI &resource) override;
};

class DatasetTextModelService final : public editor::ITextModelService,
                                      public base::AsyncReferenceCollection<editor::IResolvedTextEditorModel>
{
public:
    // fileService 只对 file:/ 方案做能力探测（对位 TextModelResolverService 注入 @IFileService）；
    // 大文件绝不通过 IFileService::readFile 全量进 C++，摄取仍走 Rust。
    explicit DatasetTextModelService(files::IFileService *fileService = nullptr);
    ~DatasetTextModelService() override;

    std::unique_ptr<base::IAsyncReference<editor::IResolvedTextEditorModel>>
    createModelReference(const foundation::URI &resource) override;
    std::unique_ptr<base::IAsyncReference<editor::IResolvedTextEditorModel>>
    createSyntheticDocument(const QString &value, const QString &languageId) override;
    std::unique_ptr<base::IDisposable>
    registerTextModelContentProvider(const QString &scheme, editor::ITextModelContentProvider *provider) override;
    bool canHandleResource(const foundation::URI &resource) const override;

private:
    std::shared_ptr<base::Deferred<editor::IResolvedTextEditorModel>>
    createReferencedObject(const std::string &key) override;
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
    std::unique_ptr<QObject> m_signalContext;
    QMetaObject::Connection m_datasetAddedConnection;
    bool m_watchingDatasets = false;
    uriIdentity::UriIdentityService m_uriIdentity;
    std::unique_ptr<DatasetTextModelContentProvider> m_datasetProvider;
};

} // namespace nextpilot::plotscope::dataset
