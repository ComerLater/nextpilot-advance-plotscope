#pragma once

// 对位 VSCode `platform/storage/common/storageService.ts` 的具体 StorageService 子类：
// 继承 AbstractStorageService（storage.ts:330），只实现基准的 abstract 钩子；
// 通用 get/store/remove/keys/flush 全在基类。本类持有 Application/Workspace 两个 `Storage`
// 内存层（对位基准子类持有的多个 IStorage），每个 `Storage` 背后是 `SQLiteStorageDatabase`。
//
// 库落点对位基准 `platform/storage/electron-main/storageMain.ts`：
//   - application / application_shared / profile：<userDataDir>/User/globalStorage/state.vscdb
//   - workspace：<userDataDir>/User/workspaceStorage/<workspaceId>/state.vscdb
// 本仓单 profile、空窗口工作区：profile 与 application_shared 落同一全局库；
// 空窗口的 workspace.id 对位 workspace.ts:156 的 'empty-window'（不是自造目录名）。
//
// `isNew(scope)` 对位 `AbstractStorageService.isNew`：读 `IS_NEW_KEY` 标记，不看文件是否存在。

#include "platform/storage/common/abstractStorageService.h"
#include "platform/storage/common/sqliteStorageDatabase.h"
#include "platform/storage/common/storageBackend.h"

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
    // 对位 storageMain.ts:183-187：marker 不存在 → 写 true（本次是新库），否则写 false。
    static void seedIsNewMarker(Storage *storage);

    SQLiteStorageDatabase *m_applicationDatabase = nullptr;
    SQLiteStorageDatabase *m_workspaceDatabase = nullptr;
    Storage *m_application = nullptr;
    Storage *m_workspace = nullptr;
};

} // namespace nextpilot::plotscope::storage
