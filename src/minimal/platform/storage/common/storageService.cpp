#include "platform/storage/common/storageService.h"

#include <QDir>
#include <QFileInfo>

namespace nextpilot::plotscope::storage {

namespace {

// 对位 `platform/workspace/common/workspace.ts:156`：空窗口工作区标识恒为 'empty-window'。
// 本仓 minimal 裸壳没有打开文件夹（无 single-folder / multi-root），走基准的空窗口分支，
// 因此不计算 workspace id 的 md5（那是 single-folder/multi-root 才有的事）。
const QString kEmptyWindowWorkspaceId = QStringLiteral("empty-window");
const QString kStateDatabaseName = QStringLiteral("state.vscdb");

// 对位 storageMain.ts:298：<userDataDir>/User/globalStorage/state.vscdb
// （ProfileStorageMain 与 ApplicationStorageMain 同基类同路径，单 profile 即同库）。
QString globalStorageDatabasePath(const QString &userDataDir)
{
    if (userDataDir.isEmpty())
        return QString();
    return QDir(userDataDir).filePath(QStringLiteral("User/globalStorage/") + kStateDatabaseName);
}

// 对位 storageMain.ts:429：<workspaceStorageHome>/<workspace.id>/state.vscdb，
// 其中 workspaceStorageHome = <userDataDir>/User/workspaceStorage。
QString workspaceStorageFolderPath(const QString &userDataDir)
{
    if (userDataDir.isEmpty())
        return QString();
    return QDir(userDataDir).filePath(QStringLiteral("User/workspaceStorage/") + kEmptyWindowWorkspaceId);
}

QString workspaceStorageDatabasePath(const QString &userDataDir)
{
    const QString folder = workspaceStorageFolderPath(userDataDir);
    if (folder.isEmpty())
        return QString();
    return QDir(folder).filePath(kStateDatabaseName);
}

// 对位 storageMain.ts:459-473 `prepareWorkspaceStorageFolder`：判**目录**是否存在，
// 不存在才建目录并把 wasCreated 置 true（基准同时写 workspace.json 元数据；
// 空窗口没有 folder/workspace 字段，基准 `ensureWorkspaceStorageFolderMeta` 也不会写文件）。
bool prepareWorkspaceStorageFolder(const QString &userDataDir)
{
    const QString folder = workspaceStorageFolderPath(userDataDir);
    if (folder.isEmpty())
        return false;
    if (QFileInfo::exists(folder))
        return false;
    QDir().mkpath(folder);
    return true;
}

} // namespace

StorageService::StorageService(const QString &userDataDir, QObject *parent) : AbstractStorageService(parent)
{
    // 对位基准子类的 doCreate：每个 scope 一个 `Storage` + 一个 `SQLiteStorageDatabase`。
    // 无 userDataDir 时库路径为空，database 不打开，Storage 走纯内存态（已告警）。
    const bool workspaceWasCreated = prepareWorkspaceStorageFolder(userDataDir);

    m_applicationDatabase = new SQLiteStorageDatabase(globalStorageDatabasePath(userDataDir), this);
    m_workspaceDatabase = new SQLiteStorageDatabase(workspaceStorageDatabasePath(userDataDir), this);

    // 对位 storageMain.ts:436-439 / :172-176：新建库时给 Storage 传 STORAGE_DOES_NOT_EXIST，跳过整库读。
    // 全局库在基准里由 BaseProfileAwareStorageMain 直接 new Storage（不传 hint），此处照此不传。
    m_application = new Storage(m_applicationDatabase, StorageOptions{}, this);
    m_workspace =
        new Storage(m_workspaceDatabase,
                    workspaceWasCreated ? StorageOptions{StorageHint::StorageDoesNotExist} : StorageOptions{}, this);

    m_application->init();
    m_workspace->init();

    // 对位 storageMain.ts:183-189：init 后立刻把 isNew 标记写实。
    seedIsNewMarker(m_application);
    seedIsNewMarker(m_workspace);
    m_application->flush();
    m_workspace->flush();
}

void StorageService::seedIsNewMarker(Storage *storage)
{
    // 基准三态判据（storageMain.ts:183-189）：
    //   storage.getBoolean(IS_NEW_KEY) === undefined  → set(IS_NEW_KEY, true)   // 首次启动
    //   storage.getBoolean(IS_NEW_KEY) === true       → set(IS_NEW_KEY, false)  // 上次是新库，这次翻成旧库
    //   storage.getBoolean(IS_NEW_KEY) === false      → 不动
    // 基准 base Storage.getBoolean 只把 'true' 判真、其余判假；只有"键不存在"才回 undefined。
    const QString markerKey = QString::fromLatin1(IS_NEW_KEY);
    const bool exists = storage->items().contains(markerKey);
    const QString raw = storage->get(markerKey);

    if (!exists)
        storage->set(markerKey, true); // getBoolean 返回 undefined（键不存在）
    else if (raw == QStringLiteral("true"))
        storage->set(markerKey, false); // 上次是新库，本次翻成 false
    // 键存在且不是 'true'（含 'false'、脏值）：基准 getBoolean 为 false，保持不动。
}

bool StorageService::hasScope() const
{
    // 对位基准 hasScope：本仓单工作区 + 默认 profile，恒真。
    return true;
}

void StorageService::doInitialize()
{
    // 对位基准 doInitialize：Storage 构造后已 init 载入缓存，此处幂等。
}

IStorage *StorageService::getStorage(StorageScope scope) const
{
    // 对位基准子类 getStorage：单 profile 下 Profile / ApplicationShared 与 Application 同库同 Storage
    // （ProfileStorageMain 与 ApplicationStorageMain 同基类同 path）。
    switch (scope)
    {
        case StorageScope::Application:
        case StorageScope::ApplicationShared:
        case StorageScope::Profile: return m_application;
        case StorageScope::Workspace: return m_workspace;
        default: return nullptr;
    }
}

QString StorageService::getLogDetails(StorageScope scope) const
{
    switch (scope)
    {
        case StorageScope::ApplicationShared: return QStringLiteral("sqlite (applicationShared)");
        case StorageScope::Application: return QStringLiteral("sqlite (application)");
        case StorageScope::Profile: return QStringLiteral("sqlite (profile)");
        case StorageScope::Workspace: return QStringLiteral("sqlite (workspace)");
        default: return QString();
    }
}

void StorageService::switchToProfile(bool preserveData)
{
    // 对位基准 switchToProfile：本仓单 profile，无切换（骨架保留）。
    Q_UNUSED(preserveData);
}

void StorageService::switchToWorkspace(bool preserveData)
{
    // 对位基准 switchToWorkspace：本仓单工作区，无切换（骨架保留）。
    Q_UNUSED(preserveData);
}

bool StorageService::isNew(StorageScope scope) const
{
    // 对位基准 AbstractStorageService.isNew（platform/storage/common/storage.ts:629）：
    // `return this.getBoolean(IS_NEW_KEY, scope) === true;`
    return getBoolean(QString::fromLatin1(IS_NEW_KEY), scope, false);
}

} // namespace nextpilot::plotscope::storage
