#pragma once

// 对位 VSCode base/common/resources.ts:20 IExtUri 接口、:143 ExtUri 实现。
// C++ 承载：interface IExtUri → 纯虚接口；class ExtUri → 具体实现，构造注入
// ignorePathCasing 谓词（对位基准 constructor(private _ignorePathCasing)）。
// compare/isEqual/getComparisonKey 统一走 getComparisonKey 字符串比较（对位基准实现），
// 不再有 comparePath/ignorePathCasingForCompare 这类基准不存在的自造方法。

#include "base/common/uri.h"

#include <QString>

#include <functional>
#include <utility>

namespace nextpilot::plotscope::foundation {

// 对位基准 interface IExtUri（resources.ts:20）。
class IExtUri
{
public:
    virtual ~IExtUri() = default;

    // 对位基准 compare(uri1, uri2, ignoreFragment=false)：getComparisonKey 字典序。
    virtual int compare(const URI &uri1, const URI &uri2, bool ignoreFragment = false) const = 0;

    // 对位基准 isEqual(uri1?, uri2?, ignoreFragment=false)。
    virtual bool isEqual(const URI *uri1, const URI *uri2, bool ignoreFragment = false) const = 0;

    // 对位基准 getComparisonKey(uri, ignoreFragment=false)：可作 map key 的规范化字符串。
    virtual QString getComparisonKey(const URI &uri, bool ignoreFragment = false) const = 0;

    // 对位基准 ignorePathCasing(uri)：由注入谓词决定。
    virtual bool ignorePathCasing(const URI &uri) const = 0;
};

// 对位基准 class ExtUri（resources.ts:143）。
class ExtUri final : public IExtUri
{
public:
    // 对位基准 constructor(private _ignorePathCasing: (uri: URI) => boolean)。
    using IgnorePathCasing = std::function<bool(const URI &)>;
    explicit ExtUri(IgnorePathCasing ignorePathCasing) : m_ignorePathCasing(std::move(ignorePathCasing)) {}

    int compare(const URI &uri1, const URI &uri2, bool ignoreFragment = false) const override
    {
        if (uri1 == uri2)
            return 0;
        return getComparisonKey(uri1, ignoreFragment).compare(getComparisonKey(uri2, ignoreFragment));
    }

    bool isEqual(const URI *uri1, const URI *uri2, bool ignoreFragment = false) const override
    {
        if (uri1 == uri2)
            return true;
        if (!uri1 || !uri2)
            return false;
        return getComparisonKey(*uri1, ignoreFragment) == getComparisonKey(*uri2, ignoreFragment);
    }

    // 对位基准 getComparisonKey：uri.with({path: ignore?lower:undefined, fragment: ignore?null:undefined}).toString()。
    // C++ 承载：URI 用空 QString 表示"段为空"，故直接构造副本，避免 URI::with 的空串=保留语义歧义。
    QString getComparisonKey(const URI &uri, bool ignoreFragment = false) const override
    {
        const QString path = m_ignorePathCasing(uri) ? uri.path().toLower() : uri.path();
        const QString fragment = ignoreFragment ? QString{} : uri.fragment();
        return URI(uri.scheme(), uri.authority(), path, uri.query(), fragment).toString();
    }

    bool ignorePathCasing(const URI &uri) const override { return m_ignorePathCasing(uri); }

private:
    IgnorePathCasing m_ignorePathCasing;
};

// 对位基准 extUri = new ExtUri(() => false)（resources.ts:341）：默认大小写敏感。
inline const IExtUri &defaultExtUri()
{
    static ExtUri instance([](const URI &) { return false; });
    return instance;
}

// 对位基准 extUriIgnorePathCase = new ExtUri(_ => true)（resources.ts:372）。
inline const IExtUri &extUriIgnorePathCase()
{
    static ExtUri instance([](const URI &) { return true; });
    return instance;
}

} // namespace nextpilot::plotscope::foundation
