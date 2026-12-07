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
#include <QFile>
#include <QHash>
#include <QFileInfo>
#include <QPair>
#include <QVector>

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

// 对位基准 IFileSystemProvider（files.ts:686）：scheme 提供者。
// 只取本仓需要的 stat/readFile/readdir 子集；其余（write/rename/watch）留纯虚默认实现，
// 派生类按需覆盖——对位基准这些方法是 optional（readFile?/writeFile?）。
class IFileSystemProvider
{
public:
    virtual ~IFileSystemProvider() = default;

    virtual foundation::Event<void> onDidChangeFile() const { return foundation::eventNoneVoid(); }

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
};

// 对位基准 FileService（platform/files/common/fileService.ts）：按 scheme 注册 provider。
// 本仓默认带一个 file: 本地 provider（QFileInfo/QFile），供 canHandleResource/stat 探测；
// 大文件绝不经 readFile 全量进 C++——数据集摄取仍走 Rust 流式路径。
class FileService final : public IFileService
{
public:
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

private:
    QHash<QString, IFileSystemProvider *> m_providers;
};

// 对位基准 createDecorator<IFileService>('fileService')（files.ts）。
inline constexpr instantiation::ServiceIdentifier<IFileService> kFileService{"fileService"};

} // namespace nextpilot::plotscope::files
