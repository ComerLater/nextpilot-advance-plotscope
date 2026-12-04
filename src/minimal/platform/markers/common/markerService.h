#pragma once

// 对位 VSCode platform/markers/common/markerService.ts + markers.ts：
// IMarkerService / MarkerService / IMarkerData / IMarker / IResourceMarker /
// MarkerStatistics / IMarkerReadOptions / IMarkerChangeOptions 集中于此。
// 基准 URI 在 C++ 侧以 QString 承载（语言差异，同 IResourceEditorInput→QString 定调）；
// 基准 Event<readonly URI[]> 以 Qt 信号 markerChanged 承载（headless 可链，Qt Core）。

#include "platform/markers/common/markers.h"

#include <QObject>
#include <QString>
#include <QVector>

namespace nextpilot::plotscope::markers {

// 对位基准 markers.ts:115 IMarkerData。
struct IMarkerData
{
    QString code;
    MarkerSeverity severity = MarkerSeverity::Hint;
    QString message;
    QString source;
    int startLineNumber = 0;
    int startColumn = 0;
    int endLineNumber = 0;
    int endColumn = 0;
    int modelVersionId = 0;
};

// 对位基准 markers.ts:130 IResourceMarker。
struct IResourceMarker
{
    QString resource;
    IMarkerData marker;
};

// 对位基准 markers.ts:137 IMarker（IMarkerData + owner + resource）。
struct IMarker
{
    QString owner;
    QString resource;
    IMarkerData data;
};

// 对位基准 markers.ts:152 MarkerStatistics。
struct MarkerStatistics
{
    int errors = 0;
    int warnings = 0;
    int infos = 0;
    int unknowns = 0;
};

// 对位基准 markers.ts:13 IMarkerReadOptions。
struct IMarkerReadOptions
{
    QString owner;
    QString resource;
    MarkerSeverity severity = MarkerSeverity::Hint;
};

// 对位基准 markers.ts:20 IMarkerChangeOptions。
struct IMarkerChangeOptions
{
    bool isTruncated = false;
};

// 对位基准 markerService.ts IMarkerService + markers.ts:161 MarkerService。
// C++ 承载：单例服务（进程级 INSTANCE），Qt 信号代 Event，QString 代 URI。
class MarkerService : public QObject
{
    Q_OBJECT
public:
    static MarkerService &instance();

    // 对位基准 IMarkerService::getStatistics。
    MarkerStatistics getStatistics() const;
    // 对位基准 IMarkerService::changeOne：owner+resource 下整批替换。
    void changeOne(const QString &owner, const QString &resource, const QVector<IMarkerData> &markers,
                   const IMarkerChangeOptions &options = {});
    // 对位基准 IMarkerService::changeAll。
    void changeAll(const QString &owner, const QVector<IResourceMarker> &data);
    // 对位基准 IMarkerService::remove。
    void remove(const QString &owner, const QVector<QString> &resources);
    // 对位基准 IMarkerService::read(filter?)。
    QVector<IMarker> read(const IMarkerReadOptions &filter = {}) const;
    // 对位基准 IMarkerService::isSourceTruncated。
    bool isSourceTruncated(const QString &resource) const;
    // 对位基准 IMarkerService::clear（markers.ts 实现层）——卸载/复位用。
    void clear();

Q_SIGNALS:
    // 对位基准 IMarkerService::onMarkerChanged: Event<readonly URI[]>。
    void markerChanged(const QVector<QString> &resources);

private:
    MarkerService() = default;
    QVector<IMarker> m_markers;
};

} // namespace nextpilot::plotscope::markers
