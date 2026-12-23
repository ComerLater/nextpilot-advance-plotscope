#include "PlotDocument.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>

#include <algorithm>

namespace nextpilot::plotscope::plot {
namespace {

// 文档布局树里的绘图区节点统一叫 subplot：单节点 { "kind": "subplot", "subplot": {...} }，
// 或多节点时 kind:"group" 的 children[] 里若干 subplot 节点。
// 旧 .psplot 存档（fastplot 时代）是 kind:"canvas" / "canvas" / 图表类型 viewType，
// 读取时由下列 helper 一并兼容，写回统一新字段。
bool isSubplotNode(const QJsonObject &node)
{
    const QString kind = node.value(QStringLiteral("kind")).toString();
    return kind == QLatin1String("subplot") || kind == QLatin1String("canvas");
}

QJsonObject subplotObjectOf(const QJsonObject &node)
{
    const QJsonValue subplot = node.value(QStringLiteral("subplot"));
    if (subplot.isObject())
        return subplot.toObject();
    return node.value(QStringLiteral("canvas")).toObject(); // 旧存档字段
}

QJsonObject subplotNodeOf(const QJsonObject &subplot)
{
    QJsonObject node;
    node.insert(QStringLiteral("kind"), QStringLiteral("subplot"));
    node.insert(QStringLiteral("subplot"), subplot);
    return node;
}

QJsonObject normalizedSubplotNode(const QJsonObject &node)
{
    if (!isSubplotNode(node))
        return node;
    QJsonObject subplot = subplotObjectOf(node);
    const QString legacyType = subplot.value(QStringLiteral("viewType")).toString();
    if (!legacyType.isEmpty())
    {
        if (subplot.value(QStringLiteral("chartType")).toString().isEmpty())
            subplot.insert(QStringLiteral("chartType"), legacyType);
        subplot.remove(QStringLiteral("viewType"));
    }
    return subplotNodeOf(subplot);
}

QJsonObject normalizedRoot(const QJsonObject &root)
{
    if (isSubplotNode(root))
        return normalizedSubplotNode(root);
    if (root.value(QStringLiteral("kind")).toString() != QLatin1String("group"))
        return root;
    QJsonObject next = root;
    QJsonArray children;
    for (const QJsonValue &child : root.value(QStringLiteral("children")).toArray())
        children.append(normalizedSubplotNode(child.toObject()));
    next.insert(QStringLiteral("children"), children);
    return next;
}

} // namespace

QJsonObject normalizedPlotDocument(const QJsonObject &doc)
{
    QJsonObject next = doc;
    QJsonArray pages;
    for (const QJsonValue &pageValue : doc.value(QStringLiteral("pages")).toArray())
    {
        QJsonObject page = pageValue.toObject();
        page.insert(QStringLiteral("root"), normalizedRoot(page.value(QStringLiteral("root")).toObject()));
        QJsonObject layout = page.value(QStringLiteral("layout")).toObject();
        if (layout.contains(QStringLiteral("extraAxes")))
        {
            if (!layout.contains(QStringLiteral("extraSubplots")))
                layout.insert(QStringLiteral("extraSubplots"), layout.value(QStringLiteral("extraAxes")).toInt());
            layout.remove(QStringLiteral("extraAxes"));
            page.insert(QStringLiteral("layout"), layout);
        }
        pages.append(page);
    }
    next.insert(QStringLiteral("pages"), pages);
    return next;
}

QJsonObject defaultPlotDocument()
{
    QJsonObject subplot;
    subplot.insert(QStringLiteral("id"), QStringLiteral("c1"));
    subplot.insert(QStringLiteral("chartType"), QStringLiteral("timeseries"));
    subplot.insert(QStringLiteral("title"), QStringLiteral("示例曲线"));
    QJsonArray channels;
    channels.append(QStringLiteral("demo.t"));
    channels.append(QStringLiteral("demo.y"));
    subplot.insert(QStringLiteral("channels"), channels);

    QJsonObject root;
    root.insert(QStringLiteral("kind"), QStringLiteral("subplot"));
    root.insert(QStringLiteral("subplot"), subplot);

    QJsonObject page;
    page.insert(QStringLiteral("id"), QStringLiteral("p1"));
    page.insert(QStringLiteral("title"), QStringLiteral("页 1"));
    page.insert(QStringLiteral("root"), root);

    QJsonArray pages;
    pages.append(page);

    QJsonObject doc;
    doc.insert(QStringLiteral("version"), 1);
    doc.insert(QStringLiteral("name"), QStringLiteral("新绘图"));
    doc.insert(QStringLiteral("pages"), pages);
    return doc;
}

void PlotDocument::assign(const QJsonObject &document) { m_document = normalizedPlotDocument(document); }

void PlotDocument::loadFrom(const QString &resource)
{
    QFile file(resource);
    QByteArray content;
    if (!resource.isEmpty() && file.open(QIODevice::ReadOnly))
        content = file.readAll();
    if (content.isEmpty())
    {
        m_document = defaultPlotDocument();
        return;
    }
    QJsonParseError parseError;
    const QJsonDocument parsed = QJsonDocument::fromJson(content, &parseError);
    if (parseError.error == QJsonParseError::NoError && parsed.isObject())
        m_document = normalizedPlotDocument(parsed.object());
    else
        m_document = defaultPlotDocument(); // 损坏文件回落到默认文档，不让绘图页崩掉
}

bool PlotDocument::saveTo(const QString &resource)
{
    if (resource.isEmpty() || resource.startsWith(QStringLiteral("untitled:")))
        return false;
    QFile file(resource);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    const QByteArray data = QJsonDocument(m_document).toJson(QJsonDocument::Indented);
    return file.write(data) == data.size();
}

void PlotDocument::setDirty(bool dirty)
{
    if (m_dirty == dirty)
        return;
    m_dirty = dirty;
    // 遍历副本：监听器回调里可能增删订阅。
    const auto listeners = m_dirtyListeners;
    for (const DirtyListener &listener : listeners)
        if (listener.fn)
            listener.fn(dirty);
}

int PlotDocument::addDirtyListener(std::function<void(bool)> listener)
{
    const int id = m_nextListenerId++;
    m_dirtyListeners.push_back({id, std::move(listener)});
    return id;
}

int PlotDocument::addContentListener(std::function<void()> listener)
{
    const int id = m_nextListenerId++;
    m_contentListeners.push_back({id, std::move(listener)});
    return id;
}

void PlotDocument::notifyContentChanged(int sourceId)
{
    const auto listeners = m_contentListeners;
    for (const Listener &listener : listeners)
    {
        if (listener.id == sourceId || !listener.fn)
            continue;
        listener.fn();
    }
}

int PlotDocument::addBeforeSaveHook(std::function<void()> hook)
{
    const int id = m_nextListenerId++;
    m_beforeSaveHooks.push_back({id, std::move(hook)});
    return id;
}

void PlotDocument::prepareSave()
{
    const auto hooks = m_beforeSaveHooks;
    for (const Listener &hook : hooks)
        if (hook.fn)
            hook.fn();
}

void PlotDocument::removeListener(int id)
{
    auto erase = [id](auto &list) {
        list.erase(std::remove_if(list.begin(), list.end(), [id](const auto &l) { return l.id == id; }), list.end());
    };
    erase(m_contentListeners);
    erase(m_beforeSaveHooks);
    erase(m_dirtyListeners);
}

} // namespace nextpilot::plotscope::plot
