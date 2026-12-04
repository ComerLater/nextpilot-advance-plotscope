#include "searchService.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QSet>

namespace nextpilot::plotscope::workbench {

SearchService &SearchService::instance()
{
    static SearchService self;
    return self;
}

ISearchComplete SearchService::fileSearch(const ISearchQuery &query) const
{
    ISearchComplete complete;
    // 当前实现：从 folderQueries 枚举工作区文件（对位基准 fileSearch 的本地文件 provider）。
    // 排除规则对位基准 search.exclude 的最小态：隐藏项 + 常见构建产物目录。
    static const QSet<QString> kIgnoredDirs = {QStringLiteral("build"), QStringLiteral("node_modules"),
                                               QStringLiteral("__pycache__"), QStringLiteral("venv"),
                                               QStringLiteral(".venv")};
    auto isIgnored = [](const QString &relative) {
        for (const QString &segment : relative.split(QLatin1Char('/')))
        {
            if (segment.startsWith(QLatin1Char('.')) || kIgnoredDirs.contains(segment))
                return true;
        }
        return false;
    };

    const int limit = query.maxResults > 0 ? query.maxResults : 500;
    int scanned = 0;
    for (const QString &root : query.folderQueries)
    {
        if (root.isEmpty() || !QDir(root).exists())
            continue;
        QDirIterator it(root, QDirIterator::Subdirectories);
        while (it.hasNext() && scanned < limit)
        {
            const QString path = it.next();
            const QFileInfo info(path);
            if (!info.isFile())
                continue;
            const QString relative = QDir(root).relativeFilePath(path);
            if (isIgnored(relative))
                continue;
            ++scanned;
            ISearchResult result;
            result.resource = path;
            result.previewText = relative;
            complete.results.append(result);
        }
        if (scanned >= limit)
        {
            complete.limitHit = it.hasNext();
            break;
        }
    }
    return complete;
}

ISearchComplete SearchService::textSearch(const ISearchQuery &query) const
{
    Q_UNUSED(query);
    // 骨架占位：完整文本搜索依赖 ripgrep / 文本引擎（基准 textSearchManager + ripgrep SDK），
    // 属深度复杂模块，暂不搬。lua 编辑器接入后在此实现对 folderQueries 内文件的文本匹配。
    return {};
}

bool SearchService::schemeHasFileSearchProvider(const QString &scheme) const
{
    // 当前只支持工作区本地文件（file scheme）。
    return scheme.isEmpty() || scheme == QStringLiteral("file") || scheme == QStringLiteral("workspace");
}

bool SearchService::registerSearchResultProvider(const QString &scheme, SearchProviderType type,
                                                 ISearchResultProvider *provider)
{
    Q_UNUSED(scheme);
    Q_UNUSED(type);
    Q_UNUSED(provider);
    // 骨架占位：扩展/lua 编辑器提供自定义 scheme 的文件/文本搜索时在此登记。
    // 当前无自定义 provider 消费者，登记恒返回 false（未接受），避免空壳状态。
    return false;
}

void SearchService::clearCache(const QString &cacheKey)
{
    Q_UNUSED(cacheKey);
    // 骨架占位：当前 fileSearch 不缓存结果，无需清理。
}

} // namespace nextpilot::plotscope::workbench
