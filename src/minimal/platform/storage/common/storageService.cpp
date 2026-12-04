#include "platform/storage/common/storageService.h"

#include <QDir>

namespace nextpilot::plotscope::storage {

StorageService::StorageService(const QString &userDataDir, QObject *parent) : AbstractStorageService(parent)
{
    // 与基准子类一致：在构造期建好各 scope 的 IStorage 后端。
    // 无 userDataDir 时 FileStorage 走内存态（构造时已告警），不落盘。
    const QString stateDir = userDataDir.isEmpty() ? QString() : QDir(userDataDir).filePath(QStringLiteral("state"));
    if (!stateDir.isEmpty())
        QDir().mkpath(stateDir);

    m_application = new FileStorage(QDir(stateDir).filePath(QStringLiteral("application.json")), this);
    m_workspace = new FileStorage(QDir(stateDir).filePath(QStringLiteral("workspace.json")), this);
}

bool StorageService::hasScope() const
{
    // 对位基准 hasScope：本仓单工作区 + 默认 profile，恒真（无多 profile / 多 workspace 切换）。
    return true;
}

void StorageService::doInitialize()
{
    // 对位基准 doInitialize：FileStorage 构造时已 load，故此处为幂等空实现。
}

IStorage *StorageService::getStorage(StorageScope scope) const
{
    // 对位基准子类 getStorage：按 scope 返回后端。Profile/ApplicationShared 本仓无后端。
    switch (scope)
    {
        case StorageScope::Application: return m_application;
        case StorageScope::Workspace: return m_workspace;
        default: return nullptr;
    }
}

QString StorageService::getLogDetails(StorageScope scope) const
{
    switch (scope)
    {
        case StorageScope::Application: return QStringLiteral("file (application)");
        case StorageScope::Workspace: return QStringLiteral("file (workspace)");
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
    IStorage *storage = getStorage(scope);
    auto *file = qobject_cast<FileStorage *>(storage);
    return file ? file->isNew() : true;
}

} // namespace nextpilot::plotscope::storage
