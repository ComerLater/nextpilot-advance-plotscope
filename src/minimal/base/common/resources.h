#pragma once

// 对位 VSCode base/common/resources.ts:20 IExtUri：URI 身份/比较扩展。
// C++ 承载：只取身份相关方法（compare / isEqual / getComparisonKey / ignorePathCasing），
// 逐字对齐方法名与语义；path 操作类（basename/joinPath/normalizePath 等）本仓暂不需要，
// 不预先堆占位实现。默认实现按大小写敏感（ignorePathCasing=false）。
// 供 IUriIdentityService 与 ReferenceCollection 的 key 规范化共用。

#include "base/common/uri.h"

#include <QString>

namespace nextpilot::plotscope::foundation {

// 对位基准 IExtUri（resources.ts:20）。
class IExtUri
{
public:
    virtual ~IExtUri() = default;

    // 对位基准 compare(uri1, uri2, ignoreFragment=false)：字典序，负数/0/正数。
    virtual int compare(const URI &uri1, const URI &uri2, bool ignoreFragment = false) const
    {
        const int c = uri1.scheme().compare(uri2.scheme());
        if (c != 0)
            return c;
        const int a = uri1.authority().compare(uri2.authority());
        if (a != 0)
            return a;
        const int p = comparePath(uri1.path(), uri2.path());
        if (p != 0)
            return p;
        const int q = uri1.query().compare(uri2.query());
        if (q != 0)
            return q;
        if (ignoreFragment)
            return 0;
        return uri1.fragment().compare(uri2.fragment());
    }

    // 对位基准 isEqual(uri1, uri2, ignoreFragment=false)。
    virtual bool isEqual(const URI *uri1, const URI *uri2, bool ignoreFragment = false) const
    {
        if (uri1 == uri2)
            return true;
        if (!uri1 || !uri2)
            return false;
        return compare(*uri1, *uri2, ignoreFragment) == 0;
    }

    // 对位基准 getComparisonKey(uri, ignoreFragment=false)：可作 map key 的规范化字符串。
    virtual QString getComparisonKey(const URI &uri, bool ignoreFragment = false) const
    {
        QString key = uri.scheme() + QLatin1Char(':') + uri.authority() + uri.path();
        if (!uri.query().isEmpty())
            key += QLatin1Char('?') + uri.query();
        if (!ignoreFragment && !uri.fragment().isEmpty())
            key += QLatin1Char('#') + uri.fragment();
        return key;
    }

    // 对位基准 ignorePathCasing(uri)：默认大小写敏感（false）。
    virtual bool ignorePathCasing(const URI &) const { return false; }

protected:
    int comparePath(const QString &a, const QString &b) const
    {
        if (ignorePathCasingForCompare())
            return a.compare(b, Qt::CaseInsensitive);
        return a.compare(b, Qt::CaseSensitive);
    }
    virtual bool ignorePathCasingForCompare() const { return false; }
};

// 默认 IExtUri 实例（对位基准 extUri 的共享实现）。
inline const IExtUri &defaultExtUri()
{
    static IExtUri instance;
    return instance;
}

} // namespace nextpilot::plotscope::foundation
