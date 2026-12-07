#pragma once

// 对位 VSCode workbench/services/search/common/search.ts：
// ISearchService / ISearchResultProvider / SearchProviderType / QueryType /
// ITextQuery / IFileQuery / IPatternInfo / ISearchResult / ISearchComplete。
//
// 骨架范围（用户裁定 C10：后续 lua 编辑器需要搜索/调试，先立契约骨架，
// 注释标明当前实现范围——同 AbstractStorageService 范式）：
//   - 契约名、方法名、枚举值 1:1 对齐基准；
//   - 当前只实现 fileSearch（工作区文件枚举，命令面板 % 文件搜索的真实消费者）；
//   - textSearch / 结果提供者注册 / 缓存为骨架占位，待 lua 编辑器接入 ripgrep/文本引擎后补实现；
//   - 基准 URI 以 QString 承载（C++ 语言差异），CancellationToken 以 QObject 信号/轮询承载，
//     Promise 以同步返回承载（headless 可链）。

#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <functional>

namespace nextpilot::plotscope::workbench {

// 对位基准 search.ts:60 SearchProviderType。
enum class SearchProviderType
{
    File = 0,
    Text = 1,
    AiText = 2
};

// 对位基准 search.ts:37 QueryType。
enum class QueryType
{
    File = 0,
    Text = 1,
    AiText = 2
};

// 对位基准 IPatternInfo（search.ts:213 附近）：文本搜索的 pattern 描述。
struct IPatternInfo
{
    QString pattern;
    bool isRegExp = false;
    bool isCaseSensitive = false;
    bool isWordSeparated = false;
};

// 对位基准 ICommonQueryProps / IFileQueryProps / ITextQueryProps（search.ts:92-）：
// 为避免自造类型，file/text 查询收敛到一个结构，type 区分（C++ 无 TS 判别联合，语言差异）。
struct ISearchQuery
{
    QueryType type = QueryType::File;
    QStringList folderQueries;   // 基准 folderQueries[] 的 URI → QString
    QString filePattern;         // IFileQueryProps.filePattern
    IPatternInfo contentPattern; // ITextQueryProps.contentPattern
    QString includePattern;      // glob.IExpression → 字符串（语言差异）
    QString excludePattern;      // glob.IExpression → 字符串
    int maxResults = 0;          // 0 = 不限
};

// 对位基准 ITextSearchResult（textSearchResults.ts）/ IFileMatch：一条命中。
struct ISearchResult
{
    QString resource;    // 文件 URI（QString 承载）
    QString previewText; // 命中行预览（文本搜索）
    int lineNumber = 0;  // 1-based，0 = 文件命中无行号
};

// 对位基准 ISearchComplete（search.ts）：一次搜索的完成结果。
struct ISearchComplete
{
    QList<ISearchResult> results;
    bool limitHit = false;
};

// 对位基准 ISearchResultProvider（search.ts:66）。
class ISearchResultProvider
{
public:
    virtual ~ISearchResultProvider() = default;
    virtual ISearchComplete textSearch(const ISearchQuery &query) = 0;
    virtual ISearchComplete fileSearch(const ISearchQuery &query) = 0;
};

// 对位基准 FileSearchProvider / TextSearchProvider 的默认本地实现：对 folderQueries
// 内的本地文件做枚举（fileSearch）与逐文件文本匹配（textSearch）。SearchService 构造时
// 以 file scheme 注册，让 ISearchResultProvider 契约有真实实现+注册+消费端（非接口空壳）。
class LocalSearchResultProvider final : public ISearchResultProvider
{
public:
    ISearchComplete fileSearch(const ISearchQuery &query) override;
    ISearchComplete textSearch(const ISearchQuery &query) override;
};

// 对位基准 ISearchService（search.ts:45）。C++ 承载：进程级单例 instance()
// （同 markerService 惯例），Promise → 同步返回，Event → Qt 信号。
class SearchService : public QObject
{
    Q_OBJECT
public:
    static SearchService &instance();

    // 对位基准 ISearchService::fileSearch：工作区文件枚举（当前已实现）。
    ISearchComplete fileSearch(const ISearchQuery &query) const;
    // 对位基准 ISearchService::textSearch：骨架占位，待 lua 编辑器接文本引擎。
    ISearchComplete textSearch(const ISearchQuery &query) const;
    // 对位基准 ISearchService::schemeHasFileSearchProvider：仅 workspace 文件 scheme 当前支持。
    bool schemeHasFileSearchProvider(const QString &scheme) const;
    // 对位基准 ISearchService::registerSearchResultProvider：骨架，返回是否登记成功。
    bool registerSearchResultProvider(const QString &scheme, SearchProviderType type, ISearchResultProvider *provider);
    // 对位基准 ISearchService::clearCache：骨架占位（当前无缓存）。
    void clearCache(const QString &cacheKey);

private:
    SearchService();

    // 对位基准 SearchService 的 provider 注册表（scheme → (type → provider)）。
    QHash<QString, QHash<int, ISearchResultProvider *>> m_providers;
    // 无状态实现，const 的 fileSearch/textSearch 兜底路径需调用其非 const 契约方法。
    mutable LocalSearchResultProvider m_localProvider;
};

} // namespace nextpilot::plotscope::workbench
