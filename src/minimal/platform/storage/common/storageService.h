#pragma once

// 对位 VSCode `platform/storage/common/storageService.ts` 的具体 StorageService 子类：
// 继承 AbstractStorageService（storage.ts:330），只实现基准的 abstract 钩子；
// 通用 get/store/remove/keys/flush 全在基类。本类持有 Application/Workspace 两个 FileStorage
// 后端（对位基准子类持有多个 IStorage），经 getStorage(scope) 提供给基类转发。
//
// 对位基准：RemoteStorageService / BrowserStorageService / InMemoryStorageService 的"C++ 文件落盘"
// 对应物；基准无裸 StorageService 名，本类名沿用本仓组合根注入点（workbench.common.main.cpp）。

#include "platform/storage/common/abstractStorageService.h"
#include "platform/storage/common/fileStorage.h"

namespace nextpilot::plotscope::storage {

class StorageService final : public AbstractStorageService
{
    Q_OBJECT
public:
    explicit StorageService(const QString &userDataDir, QObject *parent = nullptr);
    ~StorageService() override = default;

    bool isNew(StorageScope scope) const override;

protected:
    // 对位基准 abstract 钩子。
    bool hasScope() const override;
    void doInitialize() override;
    IStorage *getStorage(StorageScope scope) const override;
    QString getLogDetails(StorageScope scope) const override;
    void switchToProfile(bool preserveData) override;
    void switchToWorkspace(bool preserveData) override;

private:
    // 两个 scope 的文件后端；QObject 父子生命周期由 AbstractStorageService(QObject) 管理。
    FileStorage *m_application = nullptr;
    FileStorage *m_workspace = nullptr;
};

} // namespace nextpilot::plotscope::storage
