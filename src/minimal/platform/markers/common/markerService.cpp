#include "platform/markers/common/markerService.h"

namespace nextpilot::plotscope::markers {

MarkerService &MarkerService::instance()
{
    static MarkerService self;
    return self;
}

// 对位基准 MarkerService._toMarker：message 为空丢弃，行列 sanitize 为正数/递增。
static bool toMarker(const QString &owner, const QString &resource, const IMarkerData &data, IMarker *out)
{
    if (data.message.isEmpty())
        return false;
    IMarker m;
    m.owner = owner;
    m.resource = resource;
    m.data = data;
    m.data.startLineNumber = data.startLineNumber > 0 ? data.startLineNumber : 1;
    m.data.startColumn = data.startColumn > 0 ? data.startColumn : 1;
    m.data.endLineNumber = data.endLineNumber >= m.data.startLineNumber ? data.endLineNumber : m.data.startLineNumber;
    m.data.endColumn = data.endColumn > 0 ? data.endColumn : m.data.startColumn;
    *out = m;
    return true;
}

void MarkerService::changeOne(const QString &owner, const QString &resource, const QVector<IMarkerData> &markers,
                              const IMarkerChangeOptions &options)
{
    (void)options;
    // 对位基准 changeOne：先删该 (owner,resource) 全部，再整批插入。
    QVector<IMarker> kept;
    kept.reserve(m_markers.size());
    for (const IMarker &m : m_markers)
        if (!(m.owner == owner && m.resource == resource))
            kept.push_back(m);
    m_markers = kept;

    for (const IMarkerData &data : markers)
    {
        IMarker m;
        if (toMarker(owner, resource, data, &m))
            m_markers.push_back(m);
    }
    QVector<QString> changed{resource};
    Q_EMIT markerChanged(changed);
}

void MarkerService::changeAll(const QString &owner, const QVector<IResourceMarker> &data)
{
    QVector<QString> changed;
    for (const IResourceMarker &rm : data)
        changeOne(owner, rm.resource, {rm.marker});
    // changeOne 已逐个 fire；changeAll 在基准也逐资源 fire，无需聚合。
}

void MarkerService::remove(const QString &owner, const QVector<QString> &resources)
{
    for (const QString &resource : resources)
        changeOne(owner, resource, {});
}

QVector<IMarker> MarkerService::read(const IMarkerReadOptions &filter) const
{
    QVector<IMarker> result;
    for (const IMarker &m : m_markers)
    {
        if (!filter.owner.isEmpty() && m.owner != filter.owner)
            continue;
        if (!filter.resource.isEmpty() && m.resource != filter.resource)
            continue;
        result.push_back(m);
    }
    return result;
}

bool MarkerService::isSourceTruncated(const QString &resource) const
{
    // 本仓 IMarkerData 无 isTruncated 字段（基准同名字段在实现内部 IMarkers 上），
    // C++ 侧不保留截断态；恒 false，对位基准无过滤源时行为。
    (void)resource;
    return false;
}

MarkerStatistics MarkerService::getStatistics() const
{
    MarkerStatistics s;
    for (const IMarker &m : m_markers)
    {
        switch (m.data.severity)
        {
            case MarkerSeverity::Error: ++s.errors; break;
            case MarkerSeverity::Warning: ++s.warnings; break;
            case MarkerSeverity::Info: ++s.infos; break;
            default: ++s.unknowns; break;
        }
    }
    return s;
}

void MarkerService::clear() { m_markers.clear(); }

} // namespace nextpilot::plotscope::markers
