#pragma once

// 对位 VSCode platform/uriIdentity/common/uriIdentity.ts:11 IUriIdentityService。
// C++ 承载：纯接口（本仓服务定位走 ServicesAccessor/工厂，不强行引入 createDecorator）。
// 用途：dataset:/ 这类 uri 进 ReferenceCollection 前先 asCanonicalUri 规范化，
// 保证同一通道只有一份共享 model（消除大小写/路径差异导致的双份）。

#include "base/common/resources.h"
#include "base/common/uri.h"

namespace nextpilot::plotscope::uriIdentity {

// 对位基准 IUriIdentityService（uriIdentity.ts:13）。
class IUriIdentityService
{
public:
    virtual ~IUriIdentityService() = default;

    // 对位基准 readonly extUri：大小写感知的 URI 扩展。
    virtual const foundation::IExtUri &extUri() const = 0;

    // 对位基准 asCanonicalUri(uri)：返回规范化 uri（路径归一化 + 大小写折叠）。
    virtual foundation::URI asCanonicalUri(const foundation::URI &uri) const = 0;
};

// 默认实现：路径大小写折叠（Windows/本仓 dataset scheme 均按不敏感处理），
// 归一化 path 中的 "." / ".." 段。对位基准 asCanonicalUri 语义。
class UriIdentityService final : public IUriIdentityService
{
public:
    const foundation::IExtUri &extUri() const override { return m_extUri; }
    foundation::URI asCanonicalUri(const foundation::URI &uri) const override
    {
        QString normalized = normalizePath(uri.path());
        return uri.with({}, {}, normalized);
    }

private:
    class CaseInsensitiveExtUri final : public foundation::IExtUri
    {
    public:
        bool ignorePathCasing(const foundation::URI &) const override { return true; }
        bool ignorePathCasingForCompare() const override { return true; }
    } m_extUri;

    static QString normalizePath(const QString &path)
    {
        QStringList parts = path.split(QLatin1Char('/'), Qt::KeepEmptyParts);
        QStringList out;
        for (const QString &part : parts)
        {
            if (part == QStringLiteral(".") || part.isEmpty())
                continue;
            if (part == QStringLiteral(".."))
            {
                if (!out.isEmpty())
                    out.removeLast();
                continue;
            }
            out.append(part.toLower()); // 大小写折叠
        }
        return QLatin1Char('/') + out.join(QLatin1Char('/'));
    }
};

} // namespace nextpilot::plotscope::uriIdentity
