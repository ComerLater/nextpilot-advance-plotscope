#include "ParserCatalog.h"

#include "ParserProviders.h"

namespace nextpilot::plotscope::context {
namespace ParserCatalog {

namespace {

// 宿主索引只有一份，安装/撤销都在工作台启动/关闭期（单线程）；指针生命周期由安装方持有。
const IFormatIndex *g_formatIndex = nullptr;

} // namespace

const IFormatIndex *setFormatIndex(const IFormatIndex *index)
{
    const IFormatIndex *previous = g_formatIndex;
    g_formatIndex = index;
    return previous;
}

const IFormatIndex *formatIndex() { return g_formatIndex; }

QString formatForSuffix(const QString &suffix)
{
    return g_formatIndex ? g_formatIndex->idForSuffix(suffix) : QString();
}

QString formatForPath(const QString &path) { return g_formatIndex ? g_formatIndex->idForPath(path) : QString(); }

QStringList suffixes() { return g_formatIndex ? g_formatIndex->suffixes() : QStringList(); }

QStringList patterns()
{
    QStringList out;
    for (const QString &ext : suffixes())
        out << QStringLiteral("*") + ext;
    return out;
}

QStringList ids() { return g_formatIndex ? g_formatIndex->ids() : QStringList(); }

QString displayNameOf(const QString &id)
{
    if (!g_formatIndex)
        return id;
    const QString name = g_formatIndex->displayName(id);
    return name.isEmpty() ? id : name;
}

QStringList extensionsOf(const QString &id) { return g_formatIndex ? g_formatIndex->extensions(id) : QStringList(); }

bool canSniff(const QString &id)
{
    // 执行面能力位：是解析器实现自带的能力（PS_REGISTER_PARSER 元数据），不属声明索引。
    const auto *entry = parser::parserProviders::entry(id);
    return entry && entry->info.can_sniff;
}

} // namespace ParserCatalog
} // namespace nextpilot::plotscope::context
