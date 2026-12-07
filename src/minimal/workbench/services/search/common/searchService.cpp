#include "searchService.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QSet>

namespace nextpilot::plotscope::workbench {

namespace {
// 对位基准 search.exclude 的最小态：隐藏项 + 常见构建产物目录。
bool isIgnoredPath(const QString &relative)
{
    static const QSet<QString> kIgnoredDirs = {QStringLiteral("build"), QStringLiteral("node_modules"),
                                               QStringLiteral("__pycache__"), QStringLiteral("venv"),
                                               QStringLiteral(".venv")};
    for (const QString &segment : relative.split(QLatin1Char('/')))
    {
        if (segment.startsWith(QLatin1Char('.')) || kIgnoredDirs.contains(segment))
            return true;
    }
    return false;
}
} // namespace

SearchService &SearchService::instance()
{
    static SearchService self;
    return self;
}

// === LocalSearchResultProvider：本地文件/文本搜索实现（对位基准内置 provider）===

ISearchComplete LocalSearchResultProvider::fileSearch(const ISearchQuery &query)
{
    ISearchComplete complete;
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
            if (isIgnoredPath(relative))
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

ISearchComplete LocalSearchResultProvider::textSearch(const ISearchQuery &query)
{
    ISearchComplete complete;
    const QString &pattern = query.contentPattern.pattern;
    if (pattern.isEmpty())
        return complete;

    const Qt::CaseSensitivity cs = query.contentPattern.isCaseSensitive ? Qt::CaseSensitive : Qt::CaseInsensitive;
    const int limit = query.maxResults > 0 ? query.maxResults : 200;
    int found = 0;
    // 先经 fileSearch 拿候选文件集（对位基准 textSearchManager 的文件枚举 + 匹配两阶段）。
    ISearchQuery fileQuery = query;
    fileQuery.type = QueryType::File;
    const ISearchComplete files = fileSearch(fileQuery);
    for (const ISearchResult &file : files.results)
    {
        QFile f(file.resource);
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
            continue;
        int lineNo = 0;
        while (!f.atEnd() && found < limit)
        {
            const QString line = QString::fromUtf8(f.readLine()).trimmed();
            ++lineNo;
            if (!line.contains(pattern, cs))
                continue;
            ISearchResult hit;
            hit.resource = file.resource;
            hit.previewText = line;
            hit.lineNumber = lineNo;
            complete.results.append(hit);
            ++found;
        }
        if (found >= limit)
        {
            complete.limitHit = true;
            break;
        }
    }
    return complete;
}

// === SearchService：provider 注册表 + 转发（对位基准 ISearchService）===

SearchService::SearchService()
{
    // 默认以 file scheme 注册本地 provider（对位基准内置 File/TextSearchProvider）。
    registerSearchResultProvider(QStringLiteral("file"), SearchProviderType::File, &m_localProvider);
    registerSearchResultProvider(QStringLiteral("file"), SearchProviderType::Text, &m_localProvider);
}

ISearchComplete SearchService::fileSearch(const ISearchQuery &query) const
{
    // 对位基准：按 scheme 找已注册 provider 并转发；本仓 folderQueries 均为本地文件。
    const auto byType = m_providers.value(QStringLiteral("file"));
    if (auto *provider = byType.value(static_cast<int>(SearchProviderType::File)))
        return provider->fileSearch(query);
    return m_localProvider.fileSearch(query);
}

ISearchComplete SearchService::textSearch(const ISearchQuery &query) const
{
    const auto byType = m_providers.value(QStringLiteral("file"));
    if (auto *provider = byType.value(static_cast<int>(SearchProviderType::Text)))
        return provider->textSearch(query);
    return m_localProvider.textSearch(query);
}

bool SearchService::schemeHasFileSearchProvider(const QString &scheme) const
{
    if (m_providers.contains(scheme))
        return true;
    return scheme.isEmpty() || scheme == QStringLiteral("file") || scheme == QStringLiteral("workspace");
}

bool SearchService::registerSearchResultProvider(const QString &scheme, SearchProviderType type,
                                                 ISearchResultProvider *provider)
{
    if (scheme.isEmpty() || !provider)
        return false;
    m_providers[scheme].insert(static_cast<int>(type), provider);
    return true;
}

void SearchService::clearCache(const QString &cacheKey)
{
    Q_UNUSED(cacheKey);
    // 当前 fileSearch/textSearch 不缓存结果，无需清理（对位基准 clearCache 存在但此处无缓存）。
}

} // namespace nextpilot::plotscope::workbench
