#pragma once

// 对位 VSCode platform/files/common/files.ts：IFileService / IFileSystemProvider 契约。
// C++ 承载：基准 Promise<T> → 同步返回值/指针；Uint8Array → QByteArray；
// IDisposable/Event/CancellationToken 复用 base/common 契约。方法名逐字对齐基准。
// 用途：dataset 的 FFI 资源访问抽象（dataset:/ scheme 的 provider 由 contrib/dataload 实现），
// 让 ITextModelService 的 content provider 能从统一资源面取数。minimal 侧只认字节资源语义。

#include "base/common/cancellation.h"
#include "base/common/event.h"
#include "base/common/lifecycle.h"
#include "base/common/uri.h"
#include "platform/instantiation/common/instantiation.h"

#include <QByteArray>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileSystemWatcher>
#include <QHash>
#include <QFileInfo>
#include <QPair>
#include <QSet>
#include <QVector>

#include <algorithm>
#include <initializer_list>

namespace nextpilot::plotscope::files {

// 对位基准 FileType（files.ts enum）。
enum class FileType
{
    Unknown = 0,
    File = 1,
    Directory = 2,
    SymbolicLink = 64
};

// 对位基准 FileSystemProviderCapabilities（files.ts:599）。只列本仓用到的位，
// 位值与基准逐字一致（PathCaseSensitive = 1<<10）。
enum class FileSystemProviderCapabilities
{
    None = 0,
    PathCaseSensitive = 1 << 10
};

// 对位基准 IStat（files.ts）：资源 stat 结果。
struct IStat
{
    FileType type = FileType::Unknown;
    quint64 size = 0;
    quint64 mtime = 0;
};

// 对位基准 IFileContent：readFile 结果。
struct IFileContent
{
    IStat stat;
    QByteArray value;
};

// 对位基准 FileChangeType（files.ts:1007）：文件变更类型。逐字对齐基准枚举名与数值
// （基准 const enum 无显式赋值 → UPDATED=0/ADDED=1/DELETED=2）。此前写 Changed=1/Added=2/
// Deleted=3 混用了扩展 API vscode.FileChangeType 的取值，与所声称对位的内部 files.ts 不符，已修正。
enum class FileChangeType
{
    Updated = 0, // 基准 UPDATED
    Added = 1,   // 基准 ADDED
    Deleted = 2  // 基准 DELETED
};

// 对位基准 IFileChange（files.ts:1016）：单条变更。resource 以 URI 承载（本仓 QString path 同源）。
struct IFileChange
{
    foundation::URI resource;
    FileChangeType type = FileChangeType::Updated;
    // 对位基准 IFileChange.cId?: number（files.ts:1016）：关联 id，0 = 全局事件。
    // 此前用 QString correlationId 且名/类型均不符，已改为 cId + 数值承载。
    int cId = 0;
};

// 对位基准 IWatchOptions（files.ts:527）：recursive/excludes。
struct IWatchOptions
{
    bool recursive = false;
    QStringList excludes; // 对位基准 excludes（glob 串，本仓简化为后缀/目录片段）
};

// 对位基准 FileChangesEvent（files.ts:1037）：一批变更，按类型可查。
// C++ 承载：直接持有 QVector<IFileChange>，提供 contains(uri, type) 便捷查询。
class FileChangesEvent
{
public:
    explicit FileChangesEvent(QVector<IFileChange> changes = {}) : m_changes(std::move(changes)) {}

    const QVector<IFileChange> &changes() const { return m_changes; }
    bool isEmpty() const { return m_changes.isEmpty(); }

    // 对位基准 FileChangesEvent.contains(resource, ...types)（files.ts:1039）：精确匹配资源，
    // types 为空表示任意类型（基准 doContains 不传 types 时不按类型过滤）。
    bool contains(const foundation::URI &resource, std::initializer_list<FileChangeType> types = {}) const
    {
        return doContains(resource, types, false);
    }

    // 对位基准 FileChangesEvent.affects(resource, ...types)（files.ts:1047）：资源本身或其子路径。
    bool affects(const foundation::URI &resource, std::initializer_list<FileChangeType> types = {}) const
    {
        return doContains(resource, types, true);
    }

private:
    bool doContains(const foundation::URI &resource, std::initializer_list<FileChangeType> types,
                    bool includeChildren) const
    {
        if (resource.path().isEmpty())
            return false;
        const QString target = resource.toString();
        for (const IFileChange &c : m_changes)
        {
            if (!types.size() || std::find(types.begin(), types.end(), c.type) != types.end())
            {
                const QString candidate = c.resource.toString();
                if (candidate == target)
                    return true;
                if (includeChildren && candidate.startsWith(target + QLatin1Char('/')))
                    return true;
            }
        }
        return false;
    }

    QVector<IFileChange> m_changes;
};

// 对位基准 IFileSystemProvider（files.ts:686）：scheme 提供者。
// 只取本仓需要的 stat/readFile/readdir 子集；其余（write/rename/watch）留纯虚默认实现，
// 派生类按需覆盖——对位基准这些方法是 optional（readFile?/writeFile?）。
class IFileSystemProvider
{
public:
    virtual ~IFileSystemProvider() = default;

    // 对位基准 IFileSystemProvider.onDidChangeFile: Event<readonly IFileChange[]>（files.ts:689）。
    // 此前为 Event<void> 空壳，改为携带真实变更集合；无 watch 能力的 provider 仍可返回空事件。
    virtual foundation::Event<QVector<IFileChange>> onDidChangeFile() const
    {
        return foundation::eventNone<QVector<IFileChange>>();
    }

    // 对位基准 IFileSystemProvider.watch(resource, options): IDisposable（files.ts:691）。
    // 默认无 watch 能力返回空句柄；DiskFileSystemProvider 覆盖为真实 QFileSystemWatcher。
    virtual std::unique_ptr<base::IDisposable> watch(const foundation::URI &, const IWatchOptions &)
    {
        return base::toDisposable([] {});
    }

    // 对位基准 capabilities（files.ts:637）：provider 能力位。默认 None。
    virtual FileSystemProviderCapabilities capabilities() const { return FileSystemProviderCapabilities::None; }

    // 对位基准 stat(resource): Promise<IStat>。失败返回 false。
    virtual bool stat(const foundation::URI &resource, IStat &out) const = 0;

    // 对位基准 readFile(resource, opts?, token?): Promise<Uint8Array>。失败返回 false。
    virtual bool readFile(const foundation::URI &resource, foundation::CancellationToken &token, QByteArray &out) const
    {
        (void)token;
        IStat ignored;
        return stat(resource, ignored) && false;
    }

    // 对位基准 readdir(resource): Promise<[string, FileType][]>（本仓用简化对）。
    virtual bool readdir(const foundation::URI &resource, QVector<QPair<QString, FileType>> &out) const
    {
        (void)resource;
        (void)out;
        return false;
    }
};

// 对位基准 IFileService（files.ts:27）：按 scheme 注册/解析 provider。
// 基准 Promise<T> → 同步；canHandleResource 同步返回 bool。
class IFileService
{
public:
    virtual ~IFileService() = default;

    // 对位基准 registerProvider(scheme, provider): IDisposable。
    virtual std::unique_ptr<base::IDisposable> registerProvider(const QString &scheme,
                                                                IFileSystemProvider *provider) = 0;

    // 对位基准 getProvider(scheme): IFileSystemProvider | undefined。
    virtual IFileSystemProvider *getProvider(const QString &scheme) const = 0;

    // 对位基准 hasProvider(resource): boolean（files.ts:79）。
    virtual bool hasProvider(const foundation::URI &resource) const = 0;

    // 对位基准 hasCapability(resource, capability): boolean（files.ts:84）。
    virtual bool hasCapability(const foundation::URI &resource, FileSystemProviderCapabilities capability) const = 0;

    // 对位基准 canHandleResource(resource): Promise<boolean> → bool。
    virtual bool canHandleResource(const foundation::URI &resource) const = 0;

    // 对位基准 resolve(resource): Promise<IFileStat>。本仓取 metadata 子集 IStat。
    virtual bool resolve(const foundation::URI &resource, IStat &out) const = 0;

    // 对位基准 readFile(resource): Promise<IFileContent> → bool + out。
    virtual bool readFile(const foundation::URI &resource, QByteArray &out) const = 0;

    // 对位基准 IFileService.onDidFilesChange: Event<FileChangesEvent>（files.ts:95）。
    // provider 级 onDidChangeFile 由 FileService 聚合包装为 FileChangesEvent 后在此发出。
    // 无 watch 能力的最小实现可返回空事件（对位基准可选能力，不强加给只读 provider）。
    virtual foundation::Event<FileChangesEvent> onDidFilesChange() const
    {
        return foundation::eventNone<FileChangesEvent>();
    }

    // 对位基准 IFileService.watch(resource, options?): IDisposable（files.ts:248）。
    // 按 scheme 转给对应 provider；无能力者返回空句柄。
    virtual std::unique_ptr<base::IDisposable> watch(const foundation::URI &, const IWatchOptions & = {})
    {
        return base::toDisposable([] {});
    }
};

// 对位基准 DiskFileSystemProvider（platform/files/common/diskFileSystemProvider.ts）：
// file: scheme 的本地磁盘提供者，QFileInfo/QDir/QFile 承载 stat/readdir/readFile。
// 让 IFileSystemProvider 契约有真实实现与消费端，而非只有接口空壳。
class DiskFileSystemProvider final : public IFileSystemProvider
{
public:
    DiskFileSystemProvider()
    {
        // 对位基准 DiskFileSystemProvider 的 watcher client：QFileSystemWatcher 承载底层变更。
        // directoryChanged 覆盖 ADDED/DELETED，fileChanged 覆盖 UPDATED（对位基准 IFileChange.type）。
        // 三参数 connect（无 context 对象）：DiskFileSystemProvider 非 QObject，lambda 直连。
        QObject::connect(&m_watcher, &QFileSystemWatcher::fileChanged,
                         [this](const QString &path) { emitChange(path, FileChangeType::Updated); });
        QObject::connect(&m_watcher, &QFileSystemWatcher::directoryChanged,
                         [this](const QString &path) { onDirectoryChanged(path); });
    }

    foundation::Event<QVector<IFileChange>> onDidChangeFile() const override { return m_emitter.event(); }

    // 对位基准 watch(resource, options)：QFileSystemWatcher.addPath 按路径去重，
    // 返回的 disposable 只 removePath 本次路径（对位基准 IDisposable 撤销）。
    std::unique_ptr<base::IDisposable> watch(const foundation::URI &resource, const IWatchOptions &options) override
    {
        const QString path = resource.path();
        if (path.isEmpty())
            return base::toDisposable([] {});
        if (QFileInfo(path).isDir())
        {
            m_watcher.addPath(path);
            // recursive：显式枚举子目录逐个 addPath（对位基准 recursive watcher）。
            if (options.recursive)
            {
                QDirIterator it(path, QDir::Dirs | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
                while (it.hasNext())
                    m_watcher.addPath(it.next());
            }
        }
        else
        {
            m_watcher.addPath(path);
        }
        return base::toDisposable([this, path] {
            if (m_watcher.files().contains(path) || m_watcher.directories().contains(path))
                m_watcher.removePath(path);
        });
    }

    FileSystemProviderCapabilities capabilities() const override
    {
        // 本地 POSIX 文件系统大小写敏感（对位基准 Unix DiskFileSystemProvider）。
        return FileSystemProviderCapabilities::PathCaseSensitive;
    }

    bool stat(const foundation::URI &resource, IStat &out) const override
    {
        const QFileInfo info(resource.path());
        if (!info.exists())
            return false;
        out.type = info.isDir() ? FileType::Directory : (info.isSymLink() ? FileType::SymbolicLink : FileType::File);
        out.size = static_cast<quint64>(info.size());
        out.mtime = static_cast<quint64>(info.lastModified().toMSecsSinceEpoch());
        return true;
    }

    bool readFile(const foundation::URI &resource, foundation::CancellationToken &token, QByteArray &out) const override
    {
        (void)token; // 本地同步读一次完成，无中途取消点（对位基准 token 可选）
        QFile file(resource.path());
        if (!file.open(QIODevice::ReadOnly))
            return false;
        out = file.readAll();
        return true;
    }

    bool readdir(const foundation::URI &resource, QVector<QPair<QString, FileType>> &out) const override
    {
        const QDir dir(resource.path());
        if (!dir.exists())
            return false;
        for (const QFileInfo &info : dir.entryInfoList(QDir::NoDotAndDotDot | QDir::AllEntries))
        {
            const FileType type =
                info.isDir() ? FileType::Directory : (info.isSymLink() ? FileType::SymbolicLink : FileType::File);
            out.append(qMakePair(info.fileName(), type));
        }
        return true;
    }

private:
    void emitChange(const QString &path, FileChangeType type)
    {
        IFileChange change;
        change.resource = foundation::URI::file(path);
        change.type = type;
        m_emitter.fire(QVector<IFileChange>{change});
    }

    // 目录变更：对位基准 watcher 的 ADDED/DELETED——用当前文件集合与上次快照比对。
    void onDirectoryChanged(const QString &dirPath)
    {
        QSet<QString> current;
        const QDir dir(dirPath);
        for (const QFileInfo &info : dir.entryInfoList(QDir::NoDotAndDotDot | QDir::AllEntries))
            current.insert(info.absoluteFilePath());
        const QSet<QString> previous = m_dirSnapshot.value(dirPath);
        QVector<IFileChange> changes;
        for (const QString &path : current)
            if (!previous.isEmpty() && !previous.contains(path))
                changes.append({foundation::URI::file(path), FileChangeType::Added, {}});
        for (const QString &path : previous)
            if (!current.contains(path))
                changes.append({foundation::URI::file(path), FileChangeType::Deleted, {}});
        m_dirSnapshot.insert(dirPath, current);
        if (!changes.isEmpty())
            m_emitter.fire(changes);
    }

    QFileSystemWatcher m_watcher;
    foundation::Emitter<QVector<IFileChange>> m_emitter;
    QHash<QString, QSet<QString>> m_dirSnapshot;
};

// 对位基准 FileService（platform/files/common/fileService.ts）：按 scheme 注册 provider。
// 本仓默认带一个 file: 本地 provider（DiskFileSystemProvider），供 canHandleResource/stat 探测；
// 大文件绝不经 readFile 全量进 C++——数据集摄取仍走 Rust 流式路径。
class FileService final : public IFileService
{
public:
    FileService()
    {
        registerProvider(QStringLiteral("file"), &m_diskProvider);
        // 对位基准 fileService.ts:66-79：provider 级 onDidChangeFile → 包装 FileChangesEvent。
        m_diskSubscription = m_diskProvider.onDidChangeFile()(
            [this](const QVector<IFileChange> &changes) { m_changes.fire(FileChangesEvent(changes)); });
    }

    std::unique_ptr<base::IDisposable> registerProvider(const QString &scheme, IFileSystemProvider *provider) override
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

    IFileSystemProvider *getProvider(const QString &scheme) const override
    {
        return m_providers.value(scheme, nullptr);
    }

    bool hasProvider(const foundation::URI &resource) const override { return m_providers.contains(resource.scheme()); }

    bool hasCapability(const foundation::URI &resource, FileSystemProviderCapabilities capability) const override
    {
        if (auto *provider = getProvider(resource.scheme()))
            return (static_cast<int>(provider->capabilities()) & static_cast<int>(capability)) != 0;
        return false;
    }

    bool canHandleResource(const foundation::URI &resource) const override { return hasProvider(resource); }

    bool resolve(const foundation::URI &resource, IStat &out) const override
    {
        if (auto *provider = getProvider(resource.scheme()))
            return provider->stat(resource, out);
        return false;
    }

    bool readFile(const foundation::URI &resource, QByteArray &out) const override
    {
        if (auto *provider = getProvider(resource.scheme()))
        {
            foundation::CancellationTokenSource token;
            return provider->readFile(resource, token.token(), out);
        }
        return false;
    }

    foundation::Event<FileChangesEvent> onDidFilesChange() const override { return m_changes.event(); }

    // 对位基准 watch(resource, options)：按 scheme 转给 provider。
    std::unique_ptr<base::IDisposable> watch(const foundation::URI &resource, const IWatchOptions &options) override
    {
        if (auto *provider = getProvider(resource.scheme()))
            return provider->watch(resource, options);
        return base::toDisposable([] {});
    }

private:
    DiskFileSystemProvider m_diskProvider; // 默认 file: provider（对位基准 DiskFileSystemProvider）
    QHash<QString, IFileSystemProvider *> m_providers;
    mutable foundation::Emitter<FileChangesEvent> m_changes;
    // 对位基准 fileService.ts:66-79 的事件桥句柄。外部 provider（如 dataset:）暂无 watch
    // 消费者，只桥接内置 file: provider，登记为 C++ 承载差异。
    std::unique_ptr<base::IDisposable> m_diskSubscription;
};

// 对位基准 createDecorator<IFileService>('fileService')（files.ts）。
inline constexpr instantiation::ServiceIdentifier<IFileService> kFileService{"fileService"};

} // namespace nextpilot::plotscope::files
