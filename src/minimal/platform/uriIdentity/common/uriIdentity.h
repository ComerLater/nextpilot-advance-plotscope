#pragma once

// 对位 VSCode platform/uriIdentity/common/uriIdentity.ts:11 IUriIdentityService，
// 以及 uriIdentityService.ts:20 UriIdentityService 实现。
// C++ 承载：本仓服务定位走 ServicesAccessor/工厂，不强行引入 createDecorator；
// IFileService 注入构造（对位基准 constructor(@IFileService)）。
// asCanonicalUri 逐句对位基准：fileService.hasProvider 时 normalizePath → getComparisonKey
// 查缓存 → 命中 touch 复用首次登记的 canonical 形式 → 未命中登记并 _checkTrim。

#include "base/common/resources.h"
#include "base/common/uri.h"
#include "platform/files/common/files.h"
#include "platform/instantiation/common/instantiation.h"

#include <QHash>

#include <algorithm>
#include <vector>

namespace nextpilot::plotscope::uriIdentity {

// 对位基准 IUriIdentityService（uriIdentity.ts:13）。
class IUriIdentityService
{
public:
    virtual ~IUriIdentityService() = default;

    // 对位基准 readonly extUri：大小写感知的 URI 扩展。
    virtual const foundation::IExtUri &extUri() const = 0;

    // 对位基准 asCanonicalUri(uri): URI。
    virtual foundation::URI asCanonicalUri(const foundation::URI &uri) = 0;
};

// 对位基准 UriIdentityService（uriIdentityService.ts:20）。
// 维护 canonical 缓存：同一 comparisonKey 的历次形式映射到首次登记的形式。
class UriIdentityService final : public IUriIdentityService
{
public:
    // 对位基准 constructor(@IFileService private readonly _fileService)。
    explicit UriIdentityService(files::IFileService *fileService)
        : m_fileService(fileService), m_extUri([this](const foundation::URI &uri) { return ignorePathCasing(uri); })
    {
    }

    const foundation::IExtUri &extUri() const override { return m_extUri; }

    foundation::URI asCanonicalUri(const foundation::URI &uri) override
    {
        // (1) normalize URI —— 仅当 fileService.hasProvider(uri)（对位基准 uriIdentityService.ts:83）。
        foundation::URI normalized = uri;
        if (m_fileService && m_fileService->hasProvider(normalized))
            normalized = normalizePath(normalized);

        // (2) find the uri in its canonical form or use this uri to define it。
        const QString uriKey = m_extUri.getComparisonKey(normalized, true);
        auto it = m_canonicalUris.find(uriKey);
        if (it != m_canonicalUris.end())
        {
            it->touch();
            // 对位基准 item.touch().uri.with({ fragment: uri.fragment })。
            return withFragment(it->uri, uri.fragment());
        }

        // this uri is first and defines the canonical form。
        m_canonicalUris.insert(uriKey, Entry{normalized, ++clock()});
        checkTrim();
        return normalized;
    }

private:
    // 对位基准 Entry._clock（uriIdentityService.ts:12）：进程级单调时钟，touch 刷新。
    static int &clock()
    {
        static int value = 0;
        return value;
    }

    // 对位基准 Entry（uriIdentityService.ts:11）：time = Entry._clock++，touch 刷新。
    struct Entry
    {
        foundation::URI uri;
        int time = 0;
        void touch() { time = ++clock(); }
    };

    // 对位基准 ExtUri(ignorePathCasing)（uriIdentityService.ts:36）：
    // hasProvider(uri) && !hasCapability(uri, PathCaseSensitive)；无 provider 时大小写敏感
    // （虚拟文档/in-memory/私有 scheme 路径大小写敏感，基准注释明确）。
    bool ignorePathCasing(const foundation::URI &uri) const
    {
        if (!m_fileService || !m_fileService->hasProvider(uri))
            return false;
        return !m_fileService->hasCapability(uri, files::FileSystemProviderCapabilities::PathCaseSensitive);
    }

    // 对位基准 normalizePath（resources.ts:382 绑定 ExtUri.normalizePath）：
    // 折叠 "." / ".." 段与重复斜杠，不改大小写（大小写折叠由 ExtUri.getComparisonKey 负责）。
    static foundation::URI normalizePath(const foundation::URI &uri)
    {
        const QStringList parts = uri.path().split(QLatin1Char('/'), Qt::KeepEmptyParts);
        QStringList out;
        for (const QString &part : parts)
        {
            if (part.isEmpty() || part == QStringLiteral("."))
                continue;
            if (part == QStringLiteral(".."))
            {
                if (!out.isEmpty())
                    out.removeLast();
                continue;
            }
            out.append(part);
        }
        return withPath(uri, QLatin1Char('/') + out.join(QLatin1Char('/')));
    }

    // URI::with 用空串表示"保留原段"，无法表达"置空 fragment/path"，这里显式构造副本。
    static foundation::URI withFragment(const foundation::URI &uri, const QString &fragment)
    {
        return foundation::URI(uri.scheme(), uri.authority(), uri.path(), uri.query(), fragment);
    }
    static foundation::URI withPath(const foundation::URI &uri, const QString &path)
    {
        return foundation::URI(uri.scheme(), uri.authority(), path, uri.query(), uri.fragment());
    }

    // 对位基准 _checkTrim（uriIdentityService.ts:101）：超过 limit 时按 time 中位数裁剪，
    // time <= median 的删除，其余置 0。limit = 2**16。
    void checkTrim()
    {
        static constexpr int kLimit = 1 << 16;
        if (m_canonicalUris.size() < kLimit)
            return;

        clock() = 1;
        std::vector<int> times;
        times.reserve(static_cast<std::size_t>(m_canonicalUris.size()));
        for (auto it = m_canonicalUris.constBegin(); it != m_canonicalUris.constEnd(); ++it)
            times.push_back(it.value().time);
        const std::size_t medianIndex = times.size() / 2;
        std::nth_element(times.begin(), times.begin() + static_cast<std::ptrdiff_t>(medianIndex), times.end());
        const int median = times[medianIndex];

        for (auto it = m_canonicalUris.begin(); it != m_canonicalUris.end();)
        {
            if (it.value().time <= median)
                it = m_canonicalUris.erase(it);
            else
            {
                it.value().time = 0;
                ++it;
            }
        }
    }

    files::IFileService *m_fileService = nullptr;
    foundation::ExtUri m_extUri;
    QHash<QString, Entry> m_canonicalUris;
};

// 对位基准 createDecorator<IUriIdentityService>('IUriIdentityService')（uriIdentity.ts:11）。
// 服务 id 字符串逐字对齐基准（含大写 I 前缀）；1:1 铁律要求名字对上。
// 消费端经 ServicesAccessor 注入，不再各自持有实现类值成员。
inline constexpr instantiation::ServiceIdentifier<IUriIdentityService> kUriIdentityService{"IUriIdentityService"};

} // namespace nextpilot::plotscope::uriIdentity
