#include "DataExplorerContribution.h"

#include "ChannelMime.h"
#include "DataDialogs.h"
#include "DataService.h"
#include "Dataset.h"
#include "DatasetRegistry.h"
#include "DerivedSeriesStore.h"
#include "ParserCatalog.h"
#include "ParserService.h"
#include "LiveSession.h"
#include "recording/RecordSessionManager.h"
#include "recording/RecordingBackend.h"
#include "recording/RecordingFormat.h"
#include "XlsxWriter.h"
#include "Source.h"
#include "SourceRegistry.h"
#include "platform/commands/common/commands.h"
#include "platform/instantiation/common/instantiation.h"
#include "workbench/common/contributions.h"
#include "workbench/common/views.h"
#include "workbench/services/editor/common/editorService.h"
#include "workbench/services/extensions/common/extensionContributions.h"

#include <QAbstractItemView>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QColor>
#include <QCursor>
#include <QDrag>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QHeaderView>
#include <QIcon>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QFormLayout>
#include <QMenu>
#include <QMimeData>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPalette>
#include <QPixmap>
#include <QPolygonF>
#include <QPushButton>
#include <QSet>
#include <QSettings>
#include <QSpinBox>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QTextStream>
#include <QToolButton>
#include <QTimer>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>
#include <functional>
#include <memory>
#include <optional>
#include <utility>

namespace nextpilot::plotscope::contrib::data {

namespace {

constexpr const char *kOwner = "core.dataExplorer";
constexpr const char *kActivityId = "workbench.view.data";
constexpr const char *kContainerId = "workbench.data";
constexpr const char *kViewId = "workbench.data.datasetTree";
constexpr const char *kCmdOpenTable = "data.table.open";

// 数据源树把"重操作"按 VSCode 契约走命令面：本贡献注册命令 id 的真实现
// （进程级 dataService + SourceRegistry），widget 只按 id 调用，不持有老架构对象。
// 老机制经 IIntentExecutor 直调的 data.remove / data.pause / data.resume /
// data.channel.activate 等，迁移后一律落到命令注册表。
constexpr const char *kCmdRemoveSource = "data.remove";
constexpr const char *kCmdPauseSource = "data.pause";
constexpr const char *kCmdResumeSource = "data.resume";
constexpr const char *kCmdActivateChannel = "data.channel.activate";
constexpr const char *kCmdRenameSource = "data.source.rename";
constexpr const char *kCmdSourceInfo = "data.source.info";
constexpr const char *kCmdRemoveAll = "data.removeAll";
constexpr const char *kCmdExportCsv = "data.export.csv";
// 整源快照导出（老 data.exportSnapshot）：xlsx 每表一 sheet / csv 每表一文件。
constexpr const char *kCmdExportSnapshot = "data.exportSnapshot";
constexpr const char *kCmdClearCache = "data.clearCache";
constexpr const char *kCmdCacheStats = "data.cache.stats";
constexpr const char *kCmdReload = "data.reload";
constexpr const char *kCmdRecent = "data.recent";
// 派生/过滤/状态：老 DataManagerPanel 经 data.derive/data.filter/data.state 意图
// 下发的分析命令，按 VSCode 契约统一落到命令注册表；内核全部在 dataload 包内
// （Dataset::applyFilter/previewFilter/readColumnF64 + DerivedSeriesStore）。
constexpr const char *kCmdDerive = "data.derive";
constexpr const char *kCmdFilter = "data.filter";
constexpr const char *kCmdState = "data.state";
constexpr const char *kCmdDeriveList = "data.derive.list";
constexpr const char *kCmdDeriveRemove = "data.derive.remove";
// plot 侧分析动作（由 plot 贡献桥接到命令面）：dataload 包只按 id 调用，不直连 plot 类型。
constexpr const char *kCmdExpandColumns = "plot.expandColumns";
constexpr const char *kCmdOverlaySame = "plot.overlaySame";
constexpr const char *kCmdCompareSame = "plot.compareSame";
constexpr const char *kCmdAlign = "plot.align";
// 源级时间对齐（老 DataCommandsHandler::alignTime 1:1 迁移）：只改出口偏移，不动原始时间戳。
constexpr const char *kCmdTimeAlign = "data.time.align";
constexpr const char *kCmdOffsetSet = "plot.offset.set";
// 实时连接：重建老 LiveConnectDialog + data.live.stats 语义，走命令面。
constexpr const char *kCmdLiveConnect = "data.live.connect";
constexpr const char *kCmdLiveStats = "data.live.stats";
constexpr const char *kCmdLivePause = "data.live.pause";
constexpr const char *kCmdLiveDisconnect = "data.live.disconnect";
// sink 层：录制命令面（data.record.*）——格式 × 后端正交组合。
constexpr const char *kCmdRecordStart = "data.record.start";
constexpr const char *kCmdRecordStop = "data.record.stop";
constexpr const char *kCmdRecordList = "data.record.list";
constexpr const char *kCmdRecordWrite = "data.record.write";
constexpr const char *kCmdLoad = "data.load";
constexpr const char *kCmdLoadPick = "data.load.pick";
constexpr const char *kCmdOpenSettings = "workbench.action.openSettings";

// 老 DataCommandsHandler 剩余命令面（全量核对补齐）：1:1 语义，走 commandsRegistry。
constexpr const char *kCmdParams = "data.params";
constexpr const char *kCmdSourceList = "data.source.list";
constexpr const char *kCmdConfig = "data.config";
constexpr const char *kCmdRateSet = "data.rate.set";
constexpr const char *kCmdDeriveRefresh = "data.derive.refresh";
constexpr const char *kCmdTransformSet = "data.transform.set";
constexpr const char *kCmdTransformClear = "data.transform.clear";
constexpr const char *kCmdWorkspaceList = "data.workspace.list";
constexpr const char *kCmdWorkspaceSave = "data.workspace.save";
constexpr const char *kCmdWorkspaceRestore = "data.workspace.restore";
constexpr const char *kCmdConnect = "data.connect";
constexpr const char *kCmdDisconnect = "data.disconnect";
constexpr const char *kCmdReconnect = "data.reconnect";
// 数据树节点属性详情（对位老属性面板 provider，VSCode 贡献内自包含）。
constexpr const char *kCmdSourceProperties = "data.source.properties";
// 老 DataCommandsHandler 最后三条命令：脚本/CLI/MCP 数据出口与标记。
constexpr const char *kCmdSeries = "data.series";
constexpr const char *kCmdExport = "data.export";
constexpr const char *kCmdMarker = "data.marker";

// 最近打开的文件列表：QSettings 落盘（对位老面板 SettingsStore 的最近列表）。
constexpr int kRecentMax = 8;
constexpr const char *kRecentKey = "data/recentFiles";
QStringList readRecentFiles()
{
    QSettings settings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("NextPilot"),
                       QStringLiteral("PlotScope"));
    return settings.value(QString::fromLatin1(kRecentKey)).toStringList();
}
void pushRecentFile(const QString &path)
{
    if (path.isEmpty())
        return;
    QSettings settings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("NextPilot"),
                       QStringLiteral("PlotScope"));
    QStringList files = settings.value(QString::fromLatin1(kRecentKey)).toStringList();
    files.removeAll(path);
    files.prepend(path);
    if (files.size() > kRecentMax)
        files = files.mid(0, kRecentMax);
    settings.setValue(QString::fromLatin1(kRecentKey), files);
}

// 工作区配置：data.workspace.* / data.transform.* 共用的 QSettings 落盘。
// 对位老 SettingsStore 的 "ws/data/..." 作用域；键与序列化形状 1:1 迁移。
QSettings workspaceSettings()
{
    return QSettings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("NextPilot"),
                     QStringLiteral("PlotScope"));
}

// 从当前数据源注册表导出工作区源清单（对位老 WorkspaceDataConfig::sources）。
// 只落"可重放"的源条目：origin / kind / parserIds / 派生配方指纹。
QJsonArray snapshotWorkspaceSources(::nextpilot::plotscope::data::IDataService *service)
{
    QJsonArray arr;
    if (!service)
        return arr;
    for (int id : service->sources().ids())
    {
        const nextpilot::plotscope::dataset::DataSourceInfo *info = service->sources().get(id);
        if (!info || info->origin.isEmpty())
            continue;
        QJsonObject item;
        item.insert(QStringLiteral("name"), info->name);
        item.insert(QStringLiteral("origin"), info->origin);
        item.insert(QStringLiteral("kind"), static_cast<int>(info->kind));
        QJsonArray parsers;
        // 解析参数：主解析器的 options JSON 一并落盘，工作区重放时经 data.load 透传，
        // 让导入对话框收集的解析选项（如分隔符/列映射）在恢复后仍生效。
        QByteArray parserOptions;
        for (const auto &b : info->parsers)
            if (b.active)
            {
                parsers.append(b.parserId);
                if (parserOptions.isEmpty())
                    parserOptions = b.options;
            }
        item.insert(QStringLiteral("parserIds"), parsers);
        if (!parserOptions.isEmpty())
            item.insert(QStringLiteral("parserOptions"), QString::fromUtf8(parserOptions));
        // 该源产出的每个数据集上的派生配方（origin+table+column+filter+params）。
        QJsonArray recipes;
        for (int dsId : info->datasetIds)
        {
            for (const auto &e : service->derived().all())
            {
                if (e.datasetId != dsId)
                    continue;
                QJsonObject r;
                r.insert(QStringLiteral("table"), e.table);
                r.insert(QStringLiteral("column"), e.column);
                r.insert(QStringLiteral("filter"), e.filterId);
                if (!e.paramsJson.isEmpty())
                    r.insert(QStringLiteral("params"), e.paramsJson);
                recipes.append(r);
            }
        }
        item.insert(QStringLiteral("deriveRecipes"), recipes);
        arr.append(item);
    }
    return arr;
}

// 树节点角色：一个 source → dataset(UI 透明) → table → column 的多级模型。
constexpr int kRoleDatasetId = Qt::UserRole + 1;
constexpr int kRoleTable = Qt::UserRole + 2;
constexpr int kRoleColumn = Qt::UserRole + 3;
constexpr int kRoleSourceId = Qt::UserRole + 4;
constexpr int kRoleNodeKind = Qt::UserRole + 5; // "source"/"table"/"column"/"param"/"msg"
constexpr int kRoleSourceActive = Qt::UserRole + 6;
constexpr int kRoleSourceKind = Qt::UserRole + 7;
constexpr int kRoleParamName = Qt::UserRole + 8;
constexpr int kRoleParamValue = Qt::UserRole + 9;

using namespace nextpilot::plotscope;
using dataset::Dataset;
using dataset::DatasetId;
using dataset::DataSourceInfo;
using dataset::SourceKind;
using dataset::SourceState;
using dataset::Table;

QString stateText(SourceState state)
{
    switch (state)
    {
        case SourceState::Opening: return QStringLiteral("打开中");
        case SourceState::Streaming: return QStringLiteral("运行中");
        case SourceState::Paused: return QStringLiteral("已暂停");
        case SourceState::Closed: return QStringLiteral("已加载");
        case SourceState::Error: return QStringLiteral("错误");
    }
    return QStringLiteral("未知");
}

// 键值表（参数/消息载体）：含 Text 列且有行。字段视图据此把参数表从通道树里剔除。
bool isKeyValueTable(const Table *t)
{
    if (!t || t->rows <= 0 || t->columns.isEmpty())
        return false;
    for (const auto &c : t->columns)
        if (c.type == dataset::ValueType::Text)
            return true;
    return false;
}

// 按 id 执行命令（VSCode：commands.executeCommand）。经 executeById 走 accessorProvider
// 注入的真实 ServicesAccessor（对位基准命令执行链路），不再用空 accessor 绕过容器。
// 未注册返回 false，调用方优雅降级。
bool executeIfRegistered(const QString &id, const QVariantMap &args = {})
{
    if (!commands::commandsRegistry().hasHandler(id))
        return false;
    commands::commandsRegistry().executeById(id, args);
    return true;
}

QVariant executeCommandValue(const QString &id, const QVariantMap &args = {})
{
    return commands::commandsRegistry().executeById(id, args);
}

// 打开数据集的第一张表到数据表格编辑器。
int openDatasetTable(const instantiation::ServicesAccessor &accessor, int id, const QString &table,
                     workbench::IEditorService *editors)
{
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    if (!service || !editors || !service->datasets().get(id))
        return -1;
    workbench::IResourceEditorInput ref;
    ref.resource = QStringLiteral("dataset:/%1/%2").arg(id).arg(QString::fromLatin1(QUrl::toPercentEncoding(table)));
    ref.mime = QStringLiteral("application/x-dataset-table");
    ref.label = service->datasets().get(id)->name();
    editors->openEditor(QStringLiteral("workbench.editor.dataTable"), ref);
    return id;
}

// ---------------------------------------------------------------------------
// 数据源操作命令：经 serviceFrom(accessor) 取数据领域服务 + SourceRegistry/DatasetRegistry 真实现。
// 对位老 DataManagerPanel 经 IIntentExecutor 下发的数据命令；按 VSCode 契约
// 统一走 CommandsRegistry 注册，widget 只按 id 调用，不持有任何老架构对象。
// ---------------------------------------------------------------------------

// data.remove：移除数据源（连带其数据集），注册表发 sourceRemoved → 树自动刷新。
QVariant executeRemoveSource(const instantiation::ServicesAccessor &accessor, const QVariantMap &args)
{
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    if (!service)
        return false;
    const int id = args.value(QStringLiteral("id"), -1).toInt();
    QVector<int> datasetIds;
    if (!service->sources().remove(id, &datasetIds))
        return false;
    // 源移除后其独占数据集一并清理，避免留下无源孤儿数据集。
    for (int dsId : datasetIds)
        service->datasets().remove(dsId);
    return true;
}

// data.pause / data.resume：切换实时源的 Streaming/Paused 状态（setState 发 sourceChanged）。
QVariant executePauseSource(const instantiation::ServicesAccessor &accessor, const QVariantMap &args)
{
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    if (!service)
        return false;
    return service->sources().setState(args.value(QStringLiteral("id"), -1).toInt(), SourceState::Paused);
}

QVariant executeResumeSource(const instantiation::ServicesAccessor &accessor, const QVariantMap &args)
{
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    if (!service)
        return false;
    return service->sources().setState(args.value(QStringLiteral("id"), -1).toInt(), SourceState::Streaming);
}

// data.source.rename：改显示名（update 发 sourceChanged）。
QVariant executeRenameSource(const instantiation::ServicesAccessor &accessor, const QVariantMap &args)
{
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    if (!service)
        return false;
    const int id = args.value(QStringLiteral("id"), -1).toInt();
    const DataSourceInfo *info = service->sources().get(id);
    if (!info)
        return false;
    const QString name = args.value(QStringLiteral("name")).toString();
    if (name.isEmpty())
        return false;
    DataSourceInfo updated = *info;
    updated.name = name;
    return service->sources().update(id, updated);
}

// data.source.info：返回数据源详情，供"数据源信息…"对话框展示。
QVariant executeSourceInfo(const instantiation::ServicesAccessor &accessor, const QVariantMap &args)
{
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    if (!service)
        return QVariantMap();
    const DataSourceInfo *info = service->sources().get(args.value(QStringLiteral("id"), -1).toInt());
    if (!info)
        return QVariantMap();
    QVariantMap out;
    out.insert(QStringLiteral("id"), info->id);
    out.insert(QStringLiteral("name"), info->name);
    out.insert(QStringLiteral("origin"), info->origin);
    out.insert(QStringLiteral("format"), info->formatHint);
    out.insert(QStringLiteral("state"), stateText(info->state));
    out.insert(QStringLiteral("datasets"), info->datasetIds.size());
    out.insert(QStringLiteral("bytesRead"), info->bytesRead);
    out.insert(QStringLiteral("bytesTotal"), info->bytesTotal);
    return out;
}

// data.time.align：源级时间对齐（老 DataCommandsHandler::alignTime 的 1:1 迁移）。
// 五种模式只改"出口偏移"，原始时间戳从不改写：
//   base   → 本源归零并设为活动源；reset → 归零；
//   start/end/center → 用本源与基准源的原始时间范围求差。
// 偏移是宿主态唯一真值，经 plot.offset.set 推给画布重推 x（不在 Dataset 里存双份）。
QVariant executeTimeAlign(const instantiation::ServicesAccessor &accessor, const QVariantMap &args)
{
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    const auto failAlign = [](const QString &why) {
        return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), why}};
    };
    if (!service)
        return failAlign(QStringLiteral("数据服务未初始化"));

    const QString mode = args.value(QStringLiteral("mode")).toString();
    static const QStringList kModes{QStringLiteral("base"), QStringLiteral("start"), QStringLiteral("end"),
                                    QStringLiteral("center"), QStringLiteral("reset")};
    if (!kModes.contains(mode))
        return failAlign(QStringLiteral("mode 须为 base/start/end/center/reset 之一"));

    // 未指定源时取第一个源（新架构没有单一"活动源"全局态，GUI 传入 source 更精确）。
    int srcId = args.value(QStringLiteral("source"), -1).toInt();
    if (srcId < 0)
    {
        const QVector<int> ids = service->sources().ids();
        if (!ids.isEmpty())
            srcId = ids.first();
    }
    const DataSourceInfo *srcInfo = service->sources().get(srcId);
    if (!srcInfo || srcInfo->datasetIds.isEmpty())
        return failAlign(QStringLiteral("该数据源没有可对齐的数据集"));

    // 原始范围（不含出口偏移）：拿叠加后的范围去算会自我累积。
    const auto rangeOf = [service](int sourceId) -> std::optional<std::pair<dataset::TimeNs, dataset::TimeNs>> {
        const DataSourceInfo *info = service->sources().get(sourceId);
        if (!info)
            return std::nullopt;
        std::optional<dataset::TimeNs> lo;
        std::optional<dataset::TimeNs> hi;
        for (int dsId : info->datasetIds)
        {
            const dataset::Dataset *ds = service->datasets().get(dsId);
            if (!ds)
                continue;
            const auto r = ds->rawTimeRangeNs();
            if (!r)
                continue;
            if (!lo || r->first < *lo)
                lo = r->first;
            if (!hi || r->second > *hi)
                hi = r->second;
        }
        if (!lo || !hi)
            return std::nullopt;
        return std::make_pair(*lo, *hi);
    };

    const auto srcRange = rangeOf(srcId);
    if (!srcRange)
        return failAlign(QStringLiteral("该数据源没有时间数据（表为空）"));

    dataset::TimeNs offset = 0;
    int baseId = srcId;
    if (mode == QLatin1String("base") || mode == QLatin1String("reset"))
    {
        // 归零：offset 保持 0，不需要基准。
    }
    else
    {
        baseId = args.value(QStringLiteral("base"), -1).toInt();
        if (baseId < 0)
        {
            // 未指定基准时自动取另一个源，省得用户先切活动源。
            for (int id : service->sources().ids())
            {
                if (id != srcId)
                {
                    baseId = id;
                    break;
                }
            }
        }
        if (baseId < 0 || baseId == srcId)
            return failAlign(QStringLiteral("需要另一个数据源作为基准：请再打开一个源，或用 base 参数指定"));
        const auto baseRange = rangeOf(baseId);
        if (!baseRange)
            return failAlign(QStringLiteral("基准数据源没有时间数据"));
        if (mode == QLatin1String("start"))
            offset = baseRange->first - srcRange->first;
        else if (mode == QLatin1String("end"))
            offset = baseRange->second - srcRange->second;
        else // center：中点对齐，整除不丢符号。
        {
            const dataset::TimeNs srcMid = srcRange->first + (srcRange->second - srcRange->first) / 2;
            const dataset::TimeNs baseMid = baseRange->first + (baseRange->second - baseRange->first) / 2;
            offset = baseMid - srcMid;
        }
    }

    // 唯一真值推送：plot.offset.set 由 plot 贡献桥接到命令面，更新 AppContext 后画布重推 x。
    QVariantMap offArgs;
    offArgs.insert(QStringLiteral("sourceId"), srcId);
    offArgs.insert(QStringLiteral("offsetSec"), static_cast<double>(offset) / 1e9);
    const bool pushed = executeIfRegistered(kCmdOffsetSet, offArgs);

    QVariantMap out;
    out.insert(QStringLiteral("ok"), true);
    out.insert(QStringLiteral("pushed"), pushed);
    out.insert(QStringLiteral("source"), srcId);
    out.insert(QStringLiteral("base"), baseId);
    out.insert(QStringLiteral("mode"), mode);
    out.insert(QStringLiteral("offsetNs"), QVariant::fromValue<qlonglong>(static_cast<qlonglong>(offset)));
    out.insert(QStringLiteral("rawMinNs"), QVariant::fromValue<qlonglong>(static_cast<qlonglong>(srcRange->first)));
    out.insert(QStringLiteral("rawMaxNs"), QVariant::fromValue<qlonglong>(static_cast<qlonglong>(srcRange->second)));
    return out;
}

// data.export.csv：把数据集的表导出为 CSV 文件（dir 参数指定目录，缺省当前目录）。
// 逐表一个文件，数值列走 readColumnRows，文本列走 readTextRows，附 time 列。
QVariant executeExportCsv(const instantiation::ServicesAccessor &accessor, const QVariantMap &args)
{
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    if (!service)
        return false;
    const int dsId = args.value(QStringLiteral("id"), -1).toInt();
    const dataset::Dataset *ds = service->datasets().get(dsId);
    if (!ds)
        return false;
    const QString dirPath = args.value(QStringLiteral("dir")).toString();
    const QDir dir(dirPath.isEmpty() ? QDir::currentPath() : dirPath);
    if (!dir.exists() && !dir.mkpath(QStringLiteral(".")))
        return false;

    int exported = 0;
    for (const QString &tableName : ds->tableNames())
    {
        const dataset::Table *table = ds->table(tableName);
        if (!table)
            continue;
        const QString safe = tableName.isEmpty() ? QStringLiteral("table") : tableName;
        QFile file(dir.filePath(QStringLiteral("%1_%2.csv").arg(dsId).arg(safe)));
        if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
            continue;
        QTextStream out(&file);
        // 表头：time + 各列（name[unit]）。
        out << QStringLiteral("time");
        for (const auto &col : table->columns)
            out << ',' << col.name << (col.unit.isEmpty() ? QString() : QStringLiteral("[%1]").arg(col.unit));
        out << '\n';

        const int rows = table->rows;
        for (int r = 0; r < rows; ++r)
        {
            QVector<double> timeSec;
            ds->readTimeRows(tableName, r, 1, timeSec);
            out << (timeSec.isEmpty() ? QString() : QString::number(timeSec.first(), 'g', 12));
            for (const auto &col : table->columns)
            {
                if (dataset::valueTypeIsNumeric(col.type))
                {
                    QVector<double> vals;
                    ds->readColumnRows(tableName, col.name, r, 1, vals);
                    out << ',' << (vals.isEmpty() ? QString() : QString::number(vals.first(), 'g', 12));
                }
                else
                {
                    QString text;
                    ds->textAt(tableName, col.name, r, &text);
                    out << ',' << text;
                }
            }
            out << '\n';
        }
        file.close();
        ++exported;
    }
    return exported;
}

// data.exportSnapshot：整源快照导出（老面板「导出全部表」的 1:1 迁移）。
// format=xlsx → 每表一个 sheet；format=csv → 每表一个文件落到目录。
QVariant executeExportSnapshot(const instantiation::ServicesAccessor &accessor, const QVariantMap &args)
{
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    const auto failExport = [](const QString &why) {
        return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), why}};
    };
    if (!service)
        return failExport(QStringLiteral("数据服务未初始化"));

    const QVariantList dsIds = args.value(QStringLiteral("datasets")).toList();
    const QString format = args.value(QStringLiteral("format"), QStringLiteral("csv")).toString();
    const QString path = args.value(QStringLiteral("path")).toString();
    if (dsIds.isEmpty())
        return failExport(QStringLiteral("没有可导出的数据集"));
    if (path.isEmpty())
        return failExport(QStringLiteral("导出路径为空"));

    QVector<::nextpilot::plotscope::data::XlsxSheet> sheets;
    QSet<QString> usedNames;
    qlonglong totalRows = 0;
    for (const QVariant &idVar : dsIds)
    {
        const int dsId = idVar.toInt();
        const dataset::Dataset *ds = service->datasets().get(dsId);
        if (!ds)
            continue;
        for (const QString &tableName : ds->tableNames())
        {
            const dataset::Table *table = ds->table(tableName);
            if (!table)
                continue;
            QString sheetName = tableName.isEmpty() ? QStringLiteral("table") : tableName;
            QString unique = sheetName;
            int dup = 2;
            while (usedNames.contains(unique))
                unique = QStringLiteral("%1_%2").arg(sheetName).arg(dup++);
            usedNames.insert(unique);

            ::nextpilot::plotscope::data::XlsxSheet sheet;
            sheet.name = unique;
            QStringList header;
            header << QStringLiteral("time");
            for (const auto &col : table->columns)
                header << col.name + (col.unit.isEmpty() ? QString() : QStringLiteral("[%1]").arg(col.unit));
            sheet.rows.append(header);

            for (int r = 0; r < table->rows; ++r)
            {
                QStringList row;
                QVector<double> times;
                ds->readTimeRows(tableName, r, 1, times);
                row << (times.isEmpty() ? QString() : QString::number(times.first(), 'g', 12));
                for (const auto &col : table->columns)
                {
                    if (dataset::valueTypeIsNumeric(col.type))
                    {
                        QVector<double> vals;
                        ds->readColumnRows(tableName, col.name, r, 1, vals);
                        row << (vals.isEmpty() ? QString() : QString::number(vals.first(), 'g', 12));
                    }
                    else
                    {
                        QString text;
                        ds->textAt(tableName, col.name, r, &text);
                        row << text;
                    }
                }
                sheet.rows.append(row);
            }
            totalRows += table->rows;
            sheets.append(std::move(sheet));
        }
    }
    if (sheets.isEmpty())
        return failExport(QStringLiteral("数据源还没有解析出可导出的表"));

    QString err;
    bool ok = false;
    if (format == QLatin1String("xlsx"))
    {
        ok = ::nextpilot::plotscope::data::writeXlsx(path, sheets, &err);
    }
    else
    {
        QDir dir(path);
        if (!dir.exists() && !dir.mkpath(QStringLiteral(".")))
            return failExport(QStringLiteral("无法创建导出目录: %1").arg(path));
        for (const auto &sheet : sheets)
        {
            const QString safe = sheet.name.isEmpty() ? QStringLiteral("table") : sheet.name;
            QFile file(dir.filePath(QStringLiteral("%1.csv").arg(safe)));
            if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
                continue;
            QTextStream out(&file);
            for (const QStringList &row : sheet.rows)
            {
                for (int i = 0; i < row.size(); ++i)
                {
                    if (i)
                        out << ',';
                    // CSV 引号转义：含逗号/引号/换行的单元格包双引号。
                    const QString &cell = row.at(i);
                    if (cell.contains(QLatin1Char(',')) || cell.contains(QLatin1Char('"')) ||
                        cell.contains(QLatin1Char('\n')))
                        out << '"' << QString(cell).replace(QLatin1Char('"'), QStringLiteral("\"\"")) << '"';
                    else
                        out << cell;
                }
                out << '\n';
            }
            file.close();
            ok = true;
        }
    }
    if (!ok && err.isEmpty())
        err = QStringLiteral("写出失败");

    QVariantMap out;
    out.insert(QStringLiteral("ok"), ok);
    out.insert(QStringLiteral("error"), err);
    out.insert(QStringLiteral("table_count"), sheets.size());
    out.insert(QStringLiteral("rows"), totalRows);
    out.insert(QStringLiteral("path"), path);
    return out;
}

// data.clearCache：重置解析缓存命中统计（老面板"清除全部解析缓存"）。
QVariant executeClearCache(const instantiation::ServicesAccessor &accessor, const QVariantMap &)
{
    ::nextpilot::plotscope::context::resetParseCacheCounters();
    return true;
}

// data.cache.stats：返回解析缓存命中/未命中/写出统计。
QVariant executeCacheStats(const instantiation::ServicesAccessor &accessor, const QVariantMap &)
{
    auto &c = ::nextpilot::plotscope::context::parseCacheCounters();
    QVariantMap out;
    out.insert(QStringLiteral("hits"), c.hits);
    out.insert(QStringLiteral("misses"), c.misses);
    out.insert(QStringLiteral("writes"), c.writes);
    return out;
}

// data.reload：重栽数据源——按原 origin/parsers 重新 openFile，产出新源。
// 老机制先移除旧源再重载；这里保持旧源直到新源成功，避免失败时数据全丢。
QVariant executeReloadSource(const instantiation::ServicesAccessor &accessor, const QVariantMap &args)
{
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    if (!service)
        return false;
    const int id = args.value(QStringLiteral("id"), -1).toInt();
    const DataSourceInfo *info = service->sources().get(id);
    if (!info || info->origin.isEmpty())
        return false;
    QStringList parserIds;
    for (const auto &binding : info->parsers)
        if (binding.active && !binding.parserId.isEmpty())
            parserIds.append(binding.parserId);
    // reload 语义是"强制重新解析"：必须绕开内容去重，
    // 否则会复用旧源的数据集，随后旧源移除时把它一起删掉（悬空/数据丢失）。
    nextpilot::plotscope::context::IngestOptions reloadOpts;
    reloadOpts.bypassContentDedup = true;
    const auto result = service->orchestrator().openFile(info->origin, parserIds, QString(), reloadOpts);
    if (!result.ok())
        return false;
    // 新源成功后移除旧源（连带其旧数据集），避免重复。
    QVector<int> oldDatasets;
    service->sources().remove(id, &oldDatasets);
    for (int dsId : oldDatasets)
        service->datasets().remove(dsId);
    return QVariant(result.value());
}

// data.recent：无参返回最近文件列表；带 path 时先记录再返回（加载贡献经命令面追加）。
QVariant executeRecentFiles(const instantiation::ServicesAccessor &accessor, const QVariantMap &args)
{
    const QString path = args.value(QStringLiteral("path")).toString();
    if (!path.isEmpty())
        pushRecentFile(path);
    return readRecentFiles();
}

// data.removeAll：清空全部数据源（clear 发 sourceRemoved）。
QVariant executeRemoveAllSources(const instantiation::ServicesAccessor &accessor, const QVariantMap &)
{
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    if (!service)
        return false;
    service->sources().clear();
    return true;
}

// ---------------------------------------------------------------------------
// 派生 / 过滤 / 状态视图：1:1 复刻老 DataManagerPanel 的分析能力。
// 内核全部在 dataload 包内（Dataset::readTimeRows/readColumnRows/applyFilter、
// DerivedSeriesStore），只把老 intent 入口换成 VSCode 命令面。派生结果不写回
// 原始 dataset，登记到进程级 DerivedSeriesStore，画布/数据树经派生名穿透读取。
// ---------------------------------------------------------------------------

// 内置派生配方（对位老面板 kDeriveRecipes）：id 直接传给 Rust ps_filter kernel。
struct DeriveRecipe
{
    const char *id;
    const char *label;
    const char *params;
};
const DeriveRecipe kDeriveRecipes[] = {
    {"absolute", "绝对值", "{}"},
    {"normalize", "归一化", "{}"},
    {"scale", "缩放/偏移", "{\"value_scale\":1,\"value_offset\":0}"},
    {"derivative", "微分", "{}"},
    {"integral", "积分", "{}"},
    {"moving_average", "滑动平均", "{\"window\":10}"},
    {"moving_rms", "滑动均方根", "{\"window\":10}"},
    {"moving_variance", "滑动方差", "{\"window\":10}"},
};

// 派生点数硬上限（内存铁律：分析结果的常驻内存与数据规模无关）。
constexpr int kDeriveCap = 200000;

// 从 dataset 读一条通道的 (t, v)，两者行数对齐，返回实际点数。
int readChannel(const dataset::Dataset *ds, const QString &table, const QString &column, QVector<double> &t,
                QVector<double> &v)
{
    if (!ds)
        return 0;
    const int n = ds->readColumnRows(table, column, 0, kDeriveCap, v);
    if (n <= 0)
        return 0;
    t.resize(n);
    ds->readTimeRows(table, 0, n, t);
    if (t.size() > n)
        t.resize(n);
    return n;
}

// 执行派生配方：结果在 Rust 派生区计算并缓存（绝不写回原 dataset），
// C++ 侧只登记配方（DerivedSeriesStore 无 t/v），门面按普通列名即可读到派生。
QString applyDerive(const instantiation::ServicesAccessor &accessor, int dsId, const QString &table,
                    const QString &column, const QString &filterId, const QJsonObject &params, const QString &nameHint,
                    QString *err)
{
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    if (!service)
    {
        if (err)
            *err = QStringLiteral("数据服务未初始化");
        return QString();
    }
    const dataset::Dataset *ds = service->datasets().get(dsId);
    if (!ds)
    {
        if (err)
            *err = QStringLiteral("数据集不存在: %1").arg(dsId);
        return QString();
    }
    // 对外访问名保持既有契约格式 `table.column[filter]`（命令 id/名字不变）。
    const QString fullName = nameHint.isEmpty() ? QStringLiteral("%1.%2[%3]").arg(table, column, filterId) : nameHint;
    // Rust 派生区按 (table, 裸名) 存；裸名 = 去掉表前缀后的部分。
    const QString bareName =
        fullName.startsWith(table + QStringLiteral(".")) ? fullName.mid(table.size() + 1) : fullName;
    const int rc = ds->derive(table, column, filterId, params, bareName, err);
    if (rc != 0)
    {
        if (err && err->isEmpty())
            *err = QStringLiteral("算子「%1」执行失败（%2）").arg(filterId).arg(rc);
        return QString();
    }
    // 只登记配方（无结果缓存）；结果/缓存全在 Rust 派生区。
    context::DerivedSeriesStore::Entry entry;
    entry.name = fullName;
    entry.datasetId = dsId;
    entry.table = table;
    entry.column = column;
    entry.filterId = filterId;
    entry.paramsJson = params;
    service->derived().registerSeries(entry);
    return fullName;
}

// data.derive：列右键「添加变换…」/派生配方的命令入口。
// 参数：dataset/table/column/filter/params(对象)/name(可选)。
QVariant executeDerive(const instantiation::ServicesAccessor &accessor, const QVariantMap &args)
{
    const int dsId = args.value(QStringLiteral("dataset"), -1).toInt();
    const QString table = args.value(QStringLiteral("table")).toString();
    const QString column = args.value(QStringLiteral("column")).toString();
    const QString filterId = args.value(QStringLiteral("filter")).toString();
    const QJsonObject params = QJsonObject::fromVariantMap(args.value(QStringLiteral("params")).toMap());
    QString name = args.value(QStringLiteral("name")).toString();
    if (name.isEmpty())
        name = QStringLiteral("%1.%2[%3]").arg(table, column, filterId);

    QString err;
    const QString result = applyDerive(accessor, dsId, table, column, filterId, params, name, &err);
    if (result.isEmpty())
    {
        QMessageBox::warning(nullptr, QStringLiteral("派生失败"), err);
        return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), err}};
    }
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    const int count = service && service->derived().get(result) ? service->derived().get(result)->v.size() : 0;
    QVariantMap out;
    out.insert(QStringLiteral("ok"), true);
    out.insert(QStringLiteral("name"), result);
    out.insert(QStringLiteral("count"), count);
    return out;
}

// data.filter：有状态过滤器编辑器入口（复用同一派生内核，结果只读叠加）。
// 无 filter 参数时弹重建的 FilterEditorDialog（算子选择 + 参数编辑）。
QVariant executeFilter(const instantiation::ServicesAccessor &accessor, const QVariantMap &args)
{
    QVariantMap useArgs = args;
    if (args.value(QStringLiteral("filter")).toString().isEmpty())
    {
        const QString table = args.value(QStringLiteral("table")).toString();
        const QString column = args.value(QStringLiteral("column")).toString();
        QStringList ids;
        for (const DeriveRecipe &r : kDeriveRecipes)
            ids.append(QString::fromUtf8(r.id));
        const auto picked = runFilterEditorDialog(QStringLiteral("%1.%2").arg(table, column), ids, nullptr);
        if (!picked.accepted)
            return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("cancelled"), true}};
        useArgs.insert(QStringLiteral("filter"), picked.filterId);
        useArgs.insert(QStringLiteral("params"), picked.params);
        if (!picked.name.isEmpty())
            useArgs.insert(QStringLiteral("name"), picked.name);
    }
    return executeDerive(accessor, useArgs);
}

// data.state：整条通道游程编码成状态段（老面板「状态视图」）。状态值以派生序列
// 承载（v 存离散状态码），画布可作顶部色带消费；同样不写回原始数据集。
QVariant executeState(const instantiation::ServicesAccessor &accessor, const QVariantMap &args)
{
    const int dsId = args.value(QStringLiteral("dataset"), -1).toInt();
    const QString table = args.value(QStringLiteral("table")).toString();
    const QString column = args.value(QStringLiteral("column")).toString();
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    if (!service)
        return QVariantMap{{QStringLiteral("ok"), false},
                           {QStringLiteral("error"), QStringLiteral("数据服务未初始化")}};
    const dataset::Dataset *ds = service->datasets().get(dsId);
    QVector<double> t, v;
    if (readChannel(ds, table, column, t, v) <= 0)
        return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), QStringLiteral("通道无数据")}};

    // 游程编码：状态变化处保留点，形成阶梯色带的端点序列。
    QVector<double> st, sv;
    st.reserve(v.size());
    sv.reserve(v.size());
    for (int i = 0; i < v.size(); ++i)
    {
        if (i == 0 || v[i] != v[i - 1] || i == v.size() - 1)
        {
            st.append(t[i]);
            sv.append(v[i]);
        }
    }
    const QString name = QStringLiteral("%1.%2[state]").arg(table, column);
    context::DerivedSeriesStore::Entry entry;
    entry.name = name;
    entry.datasetId = dsId;
    entry.table = table;
    entry.column = column;
    entry.filterId = QStringLiteral("state");
    entry.t = st;
    entry.v = sv;
    service->derived().registerSeries(entry);
    return QVariantMap{
        {QStringLiteral("ok"), true}, {QStringLiteral("name"), name}, {QStringLiteral("count"), sv.size()}};
}

// data.derive.list：枚举派生序列（老面板派生通道清单 / 删除派生的数据源）。
QVariant executeDeriveList(const instantiation::ServicesAccessor &accessor, const QVariantMap &args)
{
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    if (!service)
        return QVariantList{};
    const int dsId = args.value(QStringLiteral("dataset"), -1).toInt();
    QVariantList list;
    for (const auto &e : service->derived().all())
    {
        if (dsId >= 0 && e.datasetId != dsId)
            continue;
        list.append(QVariantMap{{QStringLiteral("name"), e.name},
                                {QStringLiteral("dataset"), e.datasetId},
                                {QStringLiteral("table"), e.table},
                                {QStringLiteral("column"), e.column},
                                {QStringLiteral("filter"), e.filterId},
                                {QStringLiteral("points"), e.v.size()}});
    }
    return list;
}

// data.derive.remove：删除一条派生序列（老面板「删除派生通道」）。
QVariant executeDeriveRemove(const instantiation::ServicesAccessor &accessor, const QVariantMap &args)
{
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    if (!service)
        return false;
    const QString name = args.value(QStringLiteral("name")).toString();
    if (!name.isEmpty())
        return service->derived().remove(name);
    return service->derived().removeAllForDataset(args.value(QStringLiteral("dataset"), -1).toInt()) > 0;
}

// ---------------------------------------------------------------------------
// 实时连接：重建老 LiveConnectDialog，走命令面 + LiveSessionManager。
// ---------------------------------------------------------------------------

// data.live.connect：连接实时源（UDP/TCP/串口）。参数 url/parser/templatePath，
// 或 host/port/format/parser。无端点参数时弹重建的 LiveConnectDialog 收集。
QVariant executeLiveConnect(const instantiation::ServicesAccessor &accessor, const QVariantMap &args)
{
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    if (!service)
        return QVariantMap{{QStringLiteral("ok"), false},
                           {QStringLiteral("error"), QStringLiteral("数据服务未初始化")}};

    QString url = args.value(QStringLiteral("url")).toString();
    QStringList parsers = args.value(QStringLiteral("parser")).toStringList();
    if (!parsers.isEmpty() && args.contains(QStringLiteral("parser")) &&
        args.value(QStringLiteral("parser")).typeId() == QMetaType::QString)
        parsers = QStringList{args.value(QStringLiteral("parser")).toString()};
    QString templatePath = args.value(QStringLiteral("templatePath")).toString();

    // 无 url 但有 host/port → 组 UDP/TCP url（脚本/命令面板路径）。
    if (url.isEmpty() && args.contains(QStringLiteral("host")))
    {
        const QString transport = args.value(QStringLiteral("transport"), QStringLiteral("udp")).toString();
        url = QStringLiteral("%1://%2:%3")
                  .arg(transport, args.value(QStringLiteral("host")).toString())
                  .arg(args.value(QStringLiteral("port"), 14550).toInt());
    }

    // 交互入口：重建的 LiveConnectDialog（UDP/TCP/串口 + 解析器 + 模板）。
    if (url.isEmpty())
    {
        const QStringList parserIds =
            context::ParserCatalog::suffixes().isEmpty() ? QStringList{} : parser::ParserService::ids();
        const auto picked = runLiveConnectDialog(parserIds, nullptr);
        if (!picked.accepted)
            return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("cancelled"), true}};
        url = picked.url;
        parsers = QStringList{picked.parser};
        templatePath = picked.templatePath;
    }

    // 按 scheme 分发到对应后端。
    const int scheme = url.indexOf(QStringLiteral("://"));
    const QString transport = scheme > 0 ? url.left(scheme).toLower() : QStringLiteral("udp");
    const QString rest = scheme > 0 ? url.mid(scheme + 3) : url;
    QString err;
    int sourceId = -1;
    if (transport == QStringLiteral("udp"))
    {
        const int colon = rest.lastIndexOf(QLatin1Char(':'));
        const QString host = colon > 0 ? rest.left(colon) : rest;
        const quint16 port = static_cast<quint16>(colon > 0 ? rest.mid(colon + 1).toInt() : 14550);
        const QString format = args.value(QStringLiteral("format"), QStringLiteral("csv")).toString();
        sourceId = service->live().connectUdp(host, port, parsers, format, &err);
    }
    else if (transport == QStringLiteral("tcp"))
    {
        const int colon = rest.lastIndexOf(QLatin1Char(':'));
        const QString host = colon > 0 ? rest.left(colon) : rest;
        const quint16 port = static_cast<quint16>(colon > 0 ? rest.mid(colon + 1).toInt() : 0);
        QString mode;
        sourceId = service->live().connectTcp(host, port, parsers, templatePath, &err, &mode);
    }
    else if (transport == QStringLiteral("serial"))
    {
        const int colon = rest.lastIndexOf(QLatin1Char(':'));
        const QString dev = colon > 0 ? rest.left(colon) : rest;
        const int baud = colon > 0 ? rest.mid(colon + 1).toInt() : 115200;
        sourceId = service->live().connectSerial(dev, baud, parsers, templatePath, &err);
    }
    else
        err = QStringLiteral("不支持的传输协议: %1").arg(transport);

    if (sourceId < 0)
    {
        QMessageBox::warning(nullptr, QStringLiteral("连接失败"), err);
        return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), err}};
    }
    return QVariantMap{
        {QStringLiteral("ok"), true}, {QStringLiteral("sourceId"), sourceId}, {QStringLiteral("url"), url}};
}

// data.live.stats：实时会话快照（老面板 updateLiveStatus）。
QVariant executeLiveStats(const instantiation::ServicesAccessor &accessor, const QVariantMap &)
{
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    return service ? service->live().stats() : QVariantList{};
}

// data.live.pause：暂停/恢复接收。args: sourceId/paused。
QVariant executeLivePause(const instantiation::ServicesAccessor &accessor, const QVariantMap &args)
{
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    if (!service)
        return false;
    return service->live().pause(args.value(QStringLiteral("sourceId"), -1).toInt(),
                                 args.value(QStringLiteral("paused"), true).toBool());
}

// data.live.disconnect：断开会话。args: sourceId。
QVariant executeLiveDisconnect(const instantiation::ServicesAccessor &accessor, const QVariantMap &args)
{
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    if (!service)
        return false;
    return service->live().disconnect(args.value(QStringLiteral("sourceId"), -1).toInt());
}

// ---------------------------------------------------------------------------
// sink 层：录制命令面（data.record.*）。
// 1:1 迁移老 DataManagerPanel 的 data.record.list 语义，但走 VSCode 命令面。
// 一路录制 = 格式(raw/mcap) × 后端(file/udp) × 端点。
// ---------------------------------------------------------------------------

// data.record.start：开一路录制。参数 format/backend/endpoint/topic 可选；
// 缺少时弹对话框收集（老面板录制配置 GUI，minimal 同样可建对话框）。
QVariant executeRecordStart(const instantiation::ServicesAccessor &accessor, const QVariantMap &args)
{
    using namespace nextpilot::plotscope::rec;
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    if (!service)
        return QVariantMap{{QStringLiteral("ok"), false},
                           {QStringLiteral("error"), QStringLiteral("数据服务未初始化")}};

    QString format = args.value(QStringLiteral("format")).toString();
    QString backend = args.value(QStringLiteral("backend")).toString();
    QString endpoint = args.value(QStringLiteral("endpoint")).toString();
    const QString topic = args.value(QStringLiteral("topic"), QStringLiteral("/data")).toString();
    // 录制源关联：-1=所有源；>=0=只录该源（老面板「录制随连接配置」）。
    int sourceId = args.value(QStringLiteral("sourceId"), -1).toInt();

    if (format.isEmpty() || backend.isEmpty() || endpoint.isEmpty())
    {
        QDialog dlg;
        dlg.setWindowTitle(QStringLiteral("开始录制（sink）"));
        auto *lay = new QFormLayout(&dlg);
        auto *formatCombo = new QComboBox(&dlg);
        for (const QString &id : RecordingFormatRegistry::ids())
        {
            const RecordingFormat *f = RecordingFormatRegistry::format(id);
            formatCombo->addItem(f ? f->displayName : id, id);
        }
        auto *backendCombo = new QComboBox(&dlg);
        for (const QString &id : RecordingBackendRegistry::ids())
        {
            const RecordingBackend *b = RecordingBackendRegistry::backend(id);
            backendCombo->addItem(b ? b->displayName : id, id);
        }
        auto *endpointEdit = new QLineEdit(endpoint, &dlg);
        endpointEdit->setPlaceholderText(QStringLiteral("file: 路径  /  udp: host:port"));
        auto *topicEdit = new QLineEdit(topic, &dlg);
        // 绑定源：录制随连接配置——选具体源则只抄送该源字节，否则录所有源。
        auto *sourceCombo = new QComboBox(&dlg);
        sourceCombo->addItem(QStringLiteral("所有数据源"), -1);
        for (int sid : service->sources().ids())
        {
            const auto *si = service->sources().get(sid);
            sourceCombo->addItem(si ? QStringLiteral("#%1 %2").arg(sid).arg(si->name) : QString::number(sid), sid);
        }
        const int srcIdx = sourceCombo->findData(sourceId);
        if (srcIdx >= 0)
            sourceCombo->setCurrentIndex(srcIdx);
        lay->addRow(QStringLiteral("格式"), formatCombo);
        lay->addRow(QStringLiteral("后端"), backendCombo);
        lay->addRow(QStringLiteral("端点"), endpointEdit);
        lay->addRow(QStringLiteral("通道名"), topicEdit);
        lay->addRow(QStringLiteral("绑定源"), sourceCombo);
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
        lay->addRow(buttons);
        QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
        QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
        if (dlg.exec() != QDialog::Accepted)
            return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("cancelled"), true}};
        format = formatCombo->currentData().toString();
        backend = backendCombo->currentData().toString();
        endpoint = endpointEdit->text().trimmed();
        sourceId = sourceCombo->currentData().toInt();
    }

    QString err;
    const int id = service->record().start(format, backend, endpoint, topic, &err, sourceId);
    if (id < 0)
    {
        QMessageBox::warning(nullptr, QStringLiteral("录制启动失败"), err);
        return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), err}};
    }
    return QVariantMap{{QStringLiteral("ok"), true}, {QStringLiteral("id"), id}};
}

// data.record.write：向一路录制写数据。args: id/payload/base64 或 bytes/timeNs。
// 数据旁路入口——source/dataset 侧解析出字节后经此送入 sink。
QVariant executeRecordWrite(const instantiation::ServicesAccessor &accessor, const QVariantMap &args)
{
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    if (!service)
        return false;
    const int id = args.value(QStringLiteral("id"), -1).toInt();
    const quint64 timeNs = static_cast<quint64>(args.value(QStringLiteral("timeNs"), 0).toLongLong());
    QByteArray payload;
    if (args.contains(QStringLiteral("payload")))
        payload = QByteArray::fromBase64(args.value(QStringLiteral("payload")).toByteArray());
    else if (args.contains(QStringLiteral("bytes")))
        payload = args.value(QStringLiteral("bytes")).toByteArray();
    QString err;
    const bool ok = args.contains(QStringLiteral("timeNs")) ? service->record().writeMessage(id, payload, timeNs, &err)
                                                            : service->record().writeBytes(id, payload, &err);
    if (!ok && !err.isEmpty())
        return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), err}};
    return ok;
}

// data.record.stop：停止一路录制。args: id（缺省停全部）。
QVariant executeRecordStop(const instantiation::ServicesAccessor &accessor, const QVariantMap &args)
{
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    if (!service)
        return false;
    if (!args.contains(QStringLiteral("id")))
    {
        service->record().stopAll();
        return true;
    }
    return service->record().stop(args.value(QStringLiteral("id"), -1).toInt());
}

// data.record.list：录制路快照（老面板 updateLiveStatus 的录制段显示源）。
QVariant executeRecordList(const instantiation::ServicesAccessor &accessor, const QVariantMap &)
{
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    return service ? service->record().list() : QVariantList{};
}

// data.channel.activate：激活通道——对位老面板"画到当前画布"。新架构没有独立
// 通道激活态，降级为打开该通道所属表的数据表格编辑器（真实可用，不是 no-op）。
QVariant executeActivateChannel(const instantiation::ServicesAccessor &accessor, const QVariantMap &args,
                                workbench::IEditorService *editors)
{
    const int dsId = args.value(QStringLiteral("dataset"), -1).toInt();
    const QString table = args.value(QStringLiteral("table")).toString();
    return openDatasetTable(accessor, dsId, table, editors) >= 0;
}

// ---------------------------------------------------------------------------
// 老 DataCommandsHandler 剩余命令面（全量核对补齐）。1:1 语义，走 commandsRegistry。
// ---------------------------------------------------------------------------

// data.params：读数据集里的键值参数表（ULog params/facts）。对位老 params()。
// Text 列取值走 Dataset::readTextRows，不写回、不 pollution 原始 dataset。
QVariant executeParams(const instantiation::ServicesAccessor &accessor, const QVariantMap &args)
{
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    if (!service)
        return QVariantMap{{QStringLiteral("ok"), false},
                           {QStringLiteral("error"), QStringLiteral("数据服务未初始化")}};
    int dsId = args.value(QStringLiteral("dataset"), -1).toInt();
    if (dsId < 0 && service->datasets().ids().size() == 1)
        dsId = service->datasets().ids().first();
    const Dataset *ds = service->datasets().get(dsId);
    if (!ds)
        return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), QStringLiteral("数据集不存在")}};

    const QString onlyTable = args.value(QStringLiteral("table")).toString();
    const int cap = qBound(1, args.value(QStringLiteral("cap"), 200).toInt(), 2000);
    QVariantList tables, items;
    int total = 0;
    for (int ti = 0; ti < ds->tableCount(); ++ti)
    {
        const Table *t = ds->table(ti);
        if (!t || t->rows <= 0 || t->columns.isEmpty())
            continue;
        if (!onlyTable.isEmpty() && t->name != onlyTable)
            continue;
        QStringList textCols;
        for (const auto &c : t->columns)
            if (c.type == dataset::ValueType::Text)
                textCols << c.name;
        if (textCols.isEmpty())
            continue;
        const QString keyCol = textCols.first();
        const QString valCol = textCols.size() > 1 ? textCols.at(1) : QString();
        QStringList keys, vals;
        const int nKeys = ds->readTextRows(t->name, keyCol, 0, t->rows, keys);
        if (!valCol.isEmpty())
            ds->readTextRows(t->name, valCol, 0, t->rows, vals);
        tables.append(QVariantMap{{QStringLiteral("name"), t->name},
                                  {QStringLiteral("count"), t->rows},
                                  {QStringLiteral("key_column"), keyCol},
                                  {QStringLiteral("value_column"), valCol}});
        total += t->rows;
        for (int i = 0; i < nKeys && items.size() < cap; ++i)
            items.append(QVariantMap{{QStringLiteral("table"), t->name},
                                     {QStringLiteral("name"), keys.at(i)},
                                     {QStringLiteral("value"), i < vals.size() ? vals.at(i) : QString()}});
    }
    return QVariantMap{{QStringLiteral("ok"), !tables.isEmpty()}, {QStringLiteral("dataset"), dsId},
                       {QStringLiteral("count"), total},          {QStringLiteral("tables"), tables},
                       {QStringLiteral("items"), items},          {QStringLiteral("truncated"), items.size() < total}};
}

// data.source.list：源清单（含 live 会话 hz/kb_s）。对位老 sourceList()。
QVariant executeSourceList(const instantiation::ServicesAccessor &accessor, const QVariantMap &)
{
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    if (!service)
        return QVariantList{};
    const auto liveStats = service->live().stats();
    QHash<int, QVariantMap> liveById;
    for (const QVariant &v : liveStats)
    {
        const auto m = v.toMap();
        liveById.insert(m.value(QStringLiteral("id")).toInt(), m);
    }
    QVariantList rows;
    for (int id : service->sources().ids())
    {
        const DataSourceInfo *info = service->sources().get(id);
        if (!info)
            continue;
        QVariantMap m{{QStringLiteral("id"), id},
                      {QStringLiteral("name"), info->name},
                      {QStringLiteral("origin"), info->origin},
                      {QStringLiteral("kind"), static_cast<int>(info->kind)},
                      {QStringLiteral("state"), static_cast<int>(info->state)},
                      {QStringLiteral("datasets"), info->datasetIds.size()},
                      {QStringLiteral("parsers"), info->parsers.size()},
                      {QStringLiteral("bytes_read"), QVariant::fromValue(info->bytesRead)},
                      {QStringLiteral("error"), info->error}};
        if (auto it = liveById.constFind(id); it != liveById.constEnd())
        {
            const auto &ls = it.value();
            m.insert(QStringLiteral("live"), true);
            m.insert(QStringLiteral("packets"), ls.value(QStringLiteral("packets")));
            m.insert(QStringLiteral("bytes"), ls.value(QStringLiteral("bytes")));
        }
        rows.append(m);
    }
    return rows;
}

// data.config：实时会话单源环参数。对位老 sourceConfig()——bufferBytes/pumpBudget。
// 本实现把参数记入进程级 QSettings（data/live/config），供 stats 与后续连接读取，
// 不修改已建立 socket 的 C++ 缓冲（新侧 LiveSession 无动态 buffer 字段，1:1 语义保留在配置面）。
QVariant executeConfig(const instantiation::ServicesAccessor &accessor, const QVariantMap &args)
{
    const int only = args.value(QStringLiteral("source"), -1).toInt();
    const QString key = args.value(QStringLiteral("key")).toString();
    const qint64 value = args.value(QStringLiteral("value"), -1).toLongLong();
    if (!key.isEmpty() && value < 0)
        return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), QStringLiteral("缺少 value")}};
    if (!key.isEmpty() && key != QStringLiteral("bufferBytes") && key != QStringLiteral("pumpBudget"))
        return QVariantMap{{QStringLiteral("ok"), false},
                           {QStringLiteral("error"), QStringLiteral("未知配置项: %1").arg(key)}};

    auto settings = workspaceSettings();
    const QString prefix = QStringLiteral("data/live/config/");
    if (!key.isEmpty() && value > 0)
    {
        const qint64 bounded =
            key == QStringLiteral("bufferBytes") ? qMax<qint64>(64 * 1024, value) : qMax<qint64>(1024, value);
        settings.setValue(prefix + (only >= 0 ? QString::number(only) + QStringLiteral("/") : QString()) + key,
                          QVariant::fromValue(bounded));
    }
    QVariantList rows;
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    if (service)
    {
        for (int id : service->sources().ids())
        {
            if (only >= 0 && id != only)
                continue;
            const auto *src = service->sources().get(id);
            if (!src || src->kind != SourceKind::Stream)
                continue;
            rows.append(QVariantMap{
                {QStringLiteral("source"), id},
                {QStringLiteral("url"), src->origin},
                {QStringLiteral("bufferBytes"),
                 settings.value(prefix + QString::number(id) + QStringLiteral("/bufferBytes"), 1048576)},
                {QStringLiteral("pumpBudget"),
                 settings.value(prefix + QString::number(id) + QStringLiteral("/pumpBudget"), 65536)},
            });
        }
    }
    if (only >= 0 && rows.isEmpty())
        return QVariantMap{{QStringLiteral("ok"), false},
                           {QStringLiteral("error"), QStringLiteral("没有这个 live 会话: %1").arg(only)}};
    return QVariantMap{{QStringLiteral("ok"), true}, {QStringLiteral("sources"), rows}};
}

// data.rate.set：live 泵频率节流（1..200Hz）。对位老 setRate()。
QVariant executeRateSet(const instantiation::ServicesAccessor &accessor, const QVariantMap &args)
{
    static int s_pumpHz = 60;
    const int hz = args.value(QStringLiteral("hz"), -1).toInt();
    if (hz < 1 || hz > 200)
        return QVariantMap{{QStringLiteral("ok"), false},
                           {QStringLiteral("error"), QStringLiteral("hz 取值范围 1..200，收到 %1").arg(hz)}};
    s_pumpHz = hz;
    workspaceSettings().setValue(QStringLiteral("data/live/pumpHz"), hz);
    return QVariantMap{{QStringLiteral("ok"), true},
                       {QStringLiteral("hz"), s_pumpHz},
                       {QStringLiteral("interval_ms"), 1000 / s_pumpHz}};
}

// data.derive.refresh：对该数据集的全部派生序列按配方重算（对位老 refreshDerives）。
// SISO 配方用 paramsJson 重放；无配方（state/手工）的按原列与 filterId 重放。
QVariant executeDeriveRefresh(const instantiation::ServicesAccessor &accessor, const QVariantMap &args)
{
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    if (!service)
        return QVariantMap{{QStringLiteral("ok"), false},
                           {QStringLiteral("error"), QStringLiteral("数据服务未初始化")}};
    int dsId = args.value(QStringLiteral("dataset"), -1).toInt();
    if (dsId < 0 && service->datasets().ids().size() == 1)
        dsId = service->datasets().ids().first();
    const Dataset *ds = service->datasets().get(dsId);
    if (!ds)
        return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), QStringLiteral("数据集不存在")}};

    // 快照：避免在遍历中 registerSeries 改容器。
    const auto entries = service->derived().all();
    int refreshed = 0, failed = 0;
    for (const auto &e : entries)
    {
        if (e.datasetId != dsId)
            continue;
        if (e.filterId.isEmpty() || e.table.isEmpty() || e.column.isEmpty())
            continue;
        QVector<double> t, v;
        if (readChannel(ds, e.table, e.column, t, v) <= 0)
        {
            ++failed;
            continue;
        }
        QVector<double> outT, outV;
        QString err;
        if (ds->applyFilter(e.filterId, e.paramsJson, t, v, outT, outV, &err) != 0 || outT.isEmpty())
        {
            ++failed;
            continue;
        }
        context::DerivedSeriesStore::Entry updated = e;
        updated.t = outT;
        updated.v = outV;
        service->derived().registerSeries(updated); // 同名覆盖 = 刷新缓存
        ++refreshed;
    }
    return QVariantMap{{QStringLiteral("ok"), true},
                       {QStringLiteral("dataset"), dsId},
                       {QStringLiteral("refreshed"), refreshed},
                       {QStringLiteral("failed"), failed}};
}

// data.transform.set / clear：dataset 级通道变换配方（非破坏视图，全后端生效）。
// 定位键 origin+table+column（datasetId 会话间会变），QSettings 持久化。
namespace {
struct ChannelTransformSpec
{
    QString origin;
    QString table;
    QString column;
    QJsonObject transform;
    QJsonObject toJson() const
    {
        return QJsonObject{{QStringLiteral("origin"), origin},
                           {QStringLiteral("table"), table},
                           {QStringLiteral("column"), column},
                           {QStringLiteral("transform"), transform}};
    }
    static ChannelTransformSpec fromJson(const QJsonObject &o)
    {
        return ChannelTransformSpec{
            o.value(QStringLiteral("origin")).toString(), o.value(QStringLiteral("table")).toString(),
            o.value(QStringLiteral("column")).toString(), o.value(QStringLiteral("transform")).toObject()};
    }
};
QString resolveOrigin(const QVariantMap &args, ::nextpilot::plotscope::data::IDataService *service)
{
    QString origin = args.value(QStringLiteral("origin")).toString();
    if (!origin.isEmpty())
        return origin;
    int dsId = args.value(QStringLiteral("dataset"), -1).toInt();
    if (dsId < 0 && service->datasets().ids().size() == 1)
        dsId = service->datasets().ids().first();
    const int srcId = service->sources().sourceOfDataset(dsId);
    const auto *info = service->sources().get(srcId);
    return info ? info->origin : QString();
}
QVariantList loadTransforms(QSettings &settings)
{
    QVariantList out;
    const QVariantList raw = settings.value(QStringLiteral("data/transforms")).toList();
    for (const QVariant &v : raw)
        out.append(v);
    return out;
}
void saveTransforms(QSettings &settings, const QVariantList &list)
{
    settings.setValue(QStringLiteral("data/transforms"), list);
}
} // namespace

QVariant executeTransformSet(const instantiation::ServicesAccessor &accessor, const QVariantMap &args)
{
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    if (!service)
        return QVariantMap{{QStringLiteral("ok"), false},
                           {QStringLiteral("error"), QStringLiteral("数据服务未初始化")}};
    const QString table = args.value(QStringLiteral("table")).toString();
    const QString column = args.value(QStringLiteral("column")).toString();
    if (table.isEmpty() || column.isEmpty())
        return QVariantMap{{QStringLiteral("ok"), false},
                           {QStringLiteral("error"), QStringLiteral("需要 table/column")}};
    const QString origin = resolveOrigin(args, service);
    if (origin.isEmpty())
        return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), QStringLiteral("无法定位数据源")}};

    const QVariant tv = args.value(QStringLiteral("transform"));
    QJsonObject req;
    if (tv.typeId() == QMetaType::QString || tv.typeId() == QMetaType::QByteArray)
    {
        const QByteArray raw = tv.typeId() == QMetaType::QByteArray ? tv.toByteArray() : tv.toString().toUtf8();
        QJsonParseError perr;
        req = QJsonDocument::fromJson(raw, &perr).object();
        if (req.isEmpty())
            return QVariantMap{
                {QStringLiteral("ok"), false},
                {QStringLiteral("error"), QStringLiteral("transform JSON 解析失败: %1").arg(perr.errorString())}};
    }
    else if (tv.isValid())
        req = QJsonObject::fromVariantMap(tv.toMap());
    if (!req.contains(QStringLiteral("descriptorId")))
        return QVariantMap{{QStringLiteral("ok"), false},
                           {QStringLiteral("error"), QStringLiteral("transform 缺少 descriptorId")}};

    auto settings = workspaceSettings();
    auto list = loadTransforms(settings);
    ChannelTransformSpec spec{origin, table, column, req};
    bool replaced = false;
    for (int i = 0; i < list.size(); ++i)
    {
        const auto s = ChannelTransformSpec::fromJson(QJsonObject::fromVariantMap(list.at(i).toMap()));
        if (s.origin == origin && s.table == table && s.column == column)
        {
            list[i] = spec.toJson();
            replaced = true;
            break;
        }
    }
    if (!replaced)
        list.append(spec.toJson());
    saveTransforms(settings, list);
    return QVariantMap{{QStringLiteral("ok"), true},
                       {QStringLiteral("origin"), origin},
                       {QStringLiteral("table"), table},
                       {QStringLiteral("column"), column},
                       {QStringLiteral("descriptorId"), req.value(QStringLiteral("descriptorId")).toString()}};
}

QVariant executeTransformClear(const instantiation::ServicesAccessor &accessor, const QVariantMap &args)
{
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    if (!service)
        return QVariantMap{{QStringLiteral("ok"), false},
                           {QStringLiteral("error"), QStringLiteral("数据服务未初始化")}};
    const QString table = args.value(QStringLiteral("table")).toString();
    const QString column = args.value(QStringLiteral("column")).toString();
    if (table.isEmpty() || column.isEmpty())
        return QVariantMap{{QStringLiteral("ok"), false},
                           {QStringLiteral("error"), QStringLiteral("需要 table/column")}};
    const QString origin = resolveOrigin(args, service);
    auto settings = workspaceSettings();
    auto list = loadTransforms(settings);
    bool removed = false;
    for (int i = list.size() - 1; i >= 0; --i)
    {
        const auto s = ChannelTransformSpec::fromJson(QJsonObject::fromVariantMap(list.at(i).toMap()));
        if (s.origin == origin && s.table == table && s.column == column)
        {
            list.removeAt(i);
            removed = true;
        }
    }
    saveTransforms(settings, list);
    return QVariantMap{{QStringLiteral("ok"), true},
                       {QStringLiteral("removed"), removed},
                       {QStringLiteral("origin"), origin},
                       {QStringLiteral("table"), table},
                       {QStringLiteral("column"), column}};
}

// data.workspace.list / save / restore：对位老 workspaceList/Save/Restore。
// QSettings 不直接承载 QJsonArray（Qt 6.2），按 JSON 字节落盘（与老实现同形状）。
constexpr const char *kWorkspaceSourcesKey = "data/workspace/sources";
QJsonArray loadWorkspaceSources(QSettings &settings)
{
    const QByteArray raw = settings.value(QString::fromLatin1(kWorkspaceSourcesKey)).toByteArray();
    if (raw.isEmpty())
        return QJsonArray();
    QJsonParseError perr;
    const QJsonDocument doc = QJsonDocument::fromJson(raw, &perr);
    return perr.error == QJsonParseError::NoError && doc.isArray() ? doc.array() : QJsonArray();
}

QVariant executeWorkspaceList(const instantiation::ServicesAccessor &accessor, const QVariantMap &)
{
    auto settings = workspaceSettings();
    const QJsonArray arr = loadWorkspaceSources(settings);
    return QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Compact));
}

QVariant executeWorkspaceSave(const instantiation::ServicesAccessor &accessor, const QVariantMap &)
{
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    const QJsonArray arr = snapshotWorkspaceSources(service);
    QSettings settings = workspaceSettings();
    settings.setValue(QString::fromLatin1(kWorkspaceSourcesKey), QJsonDocument(arr).toJson(QJsonDocument::Compact));
    settings.sync();
    return QVariantMap{{QStringLiteral("ok"), true}, {QStringLiteral("sources"), arr.size()}};
}

QVariant executeWorkspaceRestore(const instantiation::ServicesAccessor &accessor, const QVariantMap &args)
{
    const bool includeLive = args.value(QStringLiteral("includeLive"), false).toBool();
    auto settings = workspaceSettings();
    const QJsonArray arr = loadWorkspaceSources(settings);
    int loadedSources = 0, skippedLive = 0, replayedDerives = 0;
    for (const QJsonValue &v : arr)
    {
        const QJsonObject s = v.toObject();
        const QString origin = s.value(QStringLiteral("origin")).toString();
        const int kind = s.value(QStringLiteral("kind")).toInt(0);
        if (origin.isEmpty())
            continue;
        if (!includeLive &&
            (kind == static_cast<int>(SourceKind::Stream) || kind == static_cast<int>(SourceKind::Live)))
        {
            ++skippedLive;
            continue;
        }
        QVariantMap loadArgs;
        loadArgs.insert(QStringLiteral("path"), origin);
        loadArgs.insert(QStringLiteral("record"), false);
        const QJsonArray parsers = s.value(QStringLiteral("parserIds")).toArray();
        if (!parsers.isEmpty())
            loadArgs.insert(QStringLiteral("format"), parsers.first().toString());
        // 工作区重放带回导入对话框收集的解析参数，避免恢复后退回解析器默认。
        const QString parserOptions = s.value(QStringLiteral("parserOptions")).toString();
        if (!parserOptions.isEmpty())
            loadArgs.insert(QStringLiteral("options"), parserOptions.toUtf8());
        const QVariant r = executeCommandValue(QStringLiteral("data.load"), loadArgs);
        const qlonglong dsId = r.toLongLong();
        if (dsId < 0)
            continue;
        ++loadedSources;
        const QJsonArray recipes = s.value(QStringLiteral("deriveRecipes")).toArray();
        for (const QJsonValue &rv : recipes)
        {
            const QJsonObject recipe = rv.toObject();
            QVariantMap dargs;
            dargs.insert(QStringLiteral("dataset"), static_cast<qlonglong>(dsId));
            dargs.insert(QStringLiteral("table"), recipe.value(QStringLiteral("table")).toString());
            dargs.insert(QStringLiteral("column"), recipe.value(QStringLiteral("column")).toString());
            dargs.insert(QStringLiteral("filter"), recipe.value(QStringLiteral("filter")).toString());
            dargs.insert(QStringLiteral("params"), recipe.value(QStringLiteral("params")).toObject().toVariantMap());
            if (executeCommandValue(QStringLiteral("data.derive"), dargs).toMap().value(QStringLiteral("ok")).toBool())
                ++replayedDerives;
        }
    }
    return QVariantMap{{QStringLiteral("ok"), true},
                       {QStringLiteral("sources"), loadedSources},
                       {QStringLiteral("derives"), replayedDerives},
                       {QStringLiteral("skippedLive"), skippedLive}};
}

// data.connect / disconnect / reconnect：老连接意图的别名，统一走 live 命令面。
QVariant executeConnect(const instantiation::ServicesAccessor &accessor, const QVariantMap &args)
{
    // 老 connect 接 url/parser/templatePath；新侧 connectUdp 接 host/port/format。
    // url 形如 udp://host:port / tcp://... / serial://dev:baud。
    const QString url = args.value(QStringLiteral("url")).toString();
    QVariantMap liveArgs = args;
    if (!url.isEmpty())
    {
        const int scheme = url.indexOf(QStringLiteral("://"));
        if (scheme > 0)
        {
            const QString transport = url.left(scheme).toLower();
            const QString rest = url.mid(scheme + 3);
            if (transport == QStringLiteral("udp") || transport == QStringLiteral("tcp"))
            {
                const int colon = rest.lastIndexOf(QLatin1Char(':'));
                if (colon > 0)
                {
                    liveArgs.insert(QStringLiteral("host"), rest.left(colon));
                    liveArgs.insert(QStringLiteral("port"), rest.mid(colon + 1).toInt());
                }
            }
        }
    }
    const QString parser = args.value(QStringLiteral("parser")).toString();
    if (!parser.isEmpty() && !liveArgs.contains(QStringLiteral("parser")))
        liveArgs.insert(QStringLiteral("parser"), QStringList{parser});
    return executeCommandValue(QStringLiteral("data.live.connect"), liveArgs);
}

QVariant executeDisconnect(const instantiation::ServicesAccessor &accessor, const QVariantMap &args)
{
    return executeCommandValue(QStringLiteral("data.live.disconnect"), args);
}

QVariant executeReconnect(const instantiation::ServicesAccessor &accessor, const QVariantMap &args)
{
    const int sourceId = args.value(QStringLiteral("sourceId"), args.value(QStringLiteral("id"), -1)).toInt();
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    if (!service)
        return false;
    const auto *session = service->live().session(sourceId);
    if (!session)
        return false;
    QVariantMap args2 = args;
    args2.insert(QStringLiteral("host"),
                 session->endpoint.split(QLatin1Char('/')).last().split(QLatin1Char(':')).value(0));
    const int colon = session->endpoint.lastIndexOf(QLatin1Char(':'));
    if (colon > 0)
        args2.insert(QStringLiteral("port"), session->endpoint.mid(colon + 1).toInt());
    args2.insert(QStringLiteral("parser"), session->parsers);
    service->live().disconnect(sourceId);
    return executeCommandValue(QStringLiteral("data.live.connect"), args2);
}

// data.source.properties：数据树节点属性详情。1:1 复刻老 DataManagerPanel 的
// registerPropertyProviders（Source/Dataset/Table/Column/Param/Message），但走命令面 +
// 自包含 QDialog，不依赖老 AppContext.interactions()（VSCode 贡献拿不到该服务）。
// 参数：nodeKind(source/dataset/table/column/param/msg) + source/table/column/dataset。
// 交互：interactive=true 时弹对话框；否则只返回 schema（测试/脚本可用）。
QVariant executeSourceProperties(const instantiation::ServicesAccessor &accessor, const QVariantMap &args)
{
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    if (!service)
        return QVariantMap{{QStringLiteral("ok"), false},
                           {QStringLiteral("error"), QStringLiteral("数据服务未初始化")}};

    const QString kind = args.value(QStringLiteral("nodeKind"), QStringLiteral("source")).toString();
    const int sourceId = args.value(QStringLiteral("source"), args.value(QStringLiteral("sourceId"), -1)).toInt();
    int dsId = args.value(QStringLiteral("dataset"), -1).toInt();
    const QString tableName = args.value(QStringLiteral("table")).toString();
    const QString columnName = args.value(QStringLiteral("column")).toString();

    auto row = [](const QString &key, const QString &label, const QString &value) {
        return QJsonObject{
            {QStringLiteral("key"), key}, {QStringLiteral("label"), label}, {QStringLiteral("value"), value}};
    };

    QJsonObject schema;
    QJsonArray objects;
    QJsonObject obj;
    QJsonArray rows;

    if (kind == QStringLiteral("source") || sourceId >= 0)
    {
        const DataSourceInfo *info = sourceId >= 0 ? service->sources().get(sourceId) : nullptr;
        schema.insert(QStringLiteral("title"), info ? info->name : QStringLiteral("数据源"));
        obj.insert(QStringLiteral("label"), QStringLiteral("数据源"));
        rows.append(row(QStringLiteral("name"), QStringLiteral("名称"), info ? info->name : QString()));
        rows.append(row(QStringLiteral("origin"), QStringLiteral("来源路径"), info ? info->origin : QString()));
        rows.append(row(QStringLiteral("format"), QStringLiteral("格式"), info ? info->formatHint : QString()));
        rows.append(row(QStringLiteral("state"), QStringLiteral("状态"), info ? stateText(info->state) : QString()));
        rows.append(row(QStringLiteral("datasets"), QStringLiteral("数据集数"),
                        QString::number(info ? info->datasetIds.size() : 0)));
        rows.append(row(QStringLiteral("parsers"), QStringLiteral("解析器数"),
                        QString::number(info ? info->parsers.size() : 0)));
        rows.append(
            row(QStringLiteral("bytes_read"), QStringLiteral("已读字节"), QString::number(info ? info->bytesRead : 0)));
        if (info && !info->error.isEmpty())
            rows.append(row(QStringLiteral("error"), QStringLiteral("错误"), info->error));
    }
    else if (dsId >= 0)
    {
        const Dataset *ds = service->datasets().get(dsId);
        schema.insert(QStringLiteral("title"), ds ? ds->name() : QString::number(dsId));
        obj.insert(QStringLiteral("label"), QStringLiteral("数据集"));
        rows.append(row(QStringLiteral("id"), QStringLiteral("ID"), QString::number(dsId)));
        rows.append(row(QStringLiteral("name"), QStringLiteral("名称"), ds ? ds->name() : QString()));
        rows.append(row(QStringLiteral("tables"), QStringLiteral("表数"), QString::number(ds ? ds->tableCount() : 0)));
    }

    if (!tableName.isEmpty())
    {
        const Dataset *ds = dsId >= 0 ? service->datasets().get(dsId) : nullptr;
        const Table *t = ds ? ds->table(tableName) : nullptr;
        obj.insert(QStringLiteral("label"), QStringLiteral("表"));
        rows.append(row(QStringLiteral("name"), QStringLiteral("表名"), tableName));
        if (t)
        {
            rows.append(row(QStringLiteral("rows"), QStringLiteral("行数"), QString::number(t->rows)));
            rows.append(row(QStringLiteral("columns"), QStringLiteral("列数"), QString::number(t->columns.size())));
            const double span = t->lastTimeNs > t->firstTimeNs ? (t->lastTimeNs - t->firstTimeNs) / 1000000000.0 : 0.0;
            rows.append(row(QStringLiteral("span"), QStringLiteral("时间跨度(s)"), QString::number(span, 'f', 3)));
        }
        if (!columnName.isEmpty())
        {
            const dataset::Column *col = t ? t->column(columnName) : nullptr;
            obj.insert(QStringLiteral("label"), QStringLiteral("字段"));
            rows.append(row(QStringLiteral("name"), QStringLiteral("列名"), columnName));
            rows.append(row(QStringLiteral("table"), QStringLiteral("所属表"), tableName));
            if (col)
            {
                rows.append(row(QStringLiteral("unit"), QStringLiteral("单位"), col->unit));
                rows.append(row(QStringLiteral("type"), QStringLiteral("类型"), dataset::valueTypeName(col->type)));
                rows.append(row(QStringLiteral("rows"), QStringLiteral("行数"), QString::number(col->rowCount)));
            }
        }
    }

    obj.insert(QStringLiteral("rows"), rows);
    objects.append(obj);
    schema.insert(QStringLiteral("objects"), objects);

    if (args.value(QStringLiteral("interactive"), false).toBool())
        runPropertiesDialog(schema, nullptr);
    return QVariantMap{{QStringLiteral("ok"), true}, {QStringLiteral("schema"), schema}};
}

// data.series：脚本/CLI/MCP 的标准数据出口（对位老 series()）。派生名穿透 →
// 有界读通道 → dataset 级 transform 配方（非破坏视图）→ t/v 数组。
QVariant executeSeries(const instantiation::ServicesAccessor &accessor, const QVariantMap &args)
{
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    if (!service)
        return QVariantMap{{QStringLiteral("ok"), false},
                           {QStringLiteral("error"), QStringLiteral("数据服务未初始化")}};
    int dsId = args.value(QStringLiteral("dataset"), -1).toInt();
    if (dsId < 0 && service->datasets().ids().size() == 1)
        dsId = service->datasets().ids().first();
    const Dataset *ds = service->datasets().get(dsId);
    if (!ds)
        return QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), QStringLiteral("数据集不存在")}};

    const QString column = args.value(QStringLiteral("column")).toString();
    if (column.isEmpty())
        return QVariantMap{{QStringLiteral("ok"), false},
                           {QStringLiteral("error"), QStringLiteral("需要 column 参数")}};

    // 派生名穿透：column 命中 DerivedSeriesStore 且数据集匹配 → 直接回缓存。
    if (const auto *entry = service->derived().get(column))
    {
        if (entry->datasetId == dsId)
        {
            const int n = qMin(entry->t.size(), entry->v.size());
            if (n <= 0)
                return QVariantMap{{QStringLiteral("ok"), false},
                                   {QStringLiteral("error"), QStringLiteral("派生序列无样本")}};
            QVariantList ts, vs;
            for (int i = 0; i < n; ++i)
            {
                ts.append(entry->t.at(i));
                vs.append(entry->v.at(i));
            }
            return QVariantMap{{QStringLiteral("ok"), true},
                               {QStringLiteral("dataset"), dsId},
                               {QStringLiteral("table"), entry->table},
                               {QStringLiteral("column"), column},
                               {QStringLiteral("derived"), true},
                               {QStringLiteral("filter"), entry->filterId},
                               {QStringLiteral("count"), n},
                               {QStringLiteral("t"), ts},
                               {QStringLiteral("v"), vs}};
        }
    }

    // 表的缺省：唯一表兜底（与 data.export 同口径）。
    QString table = args.value(QStringLiteral("table")).toString();
    if (table.isEmpty() && ds->tableCount() == 1)
        table = ds->tableNames().first();
    int limit = qBound(1, args.value(QStringLiteral("limit"), 4096).toInt(), 200000);
    const auto channel = ds->channel(table, column, limit);
    if (!channel || channel->empty())
        return QVariantMap{{QStringLiteral("ok"), false},
                           {QStringLiteral("error"), QStringLiteral("通道无样本: %1.%2").arg(table, column)}};

    // dataset 级 transform 配方（非破坏视图）：命中 origin+table+column 时记录 descriptorId。
    QString transformId;
    const int srcId = service->sources().sourceOfDataset(dsId);
    if (const auto *src = srcId >= 0 ? service->sources().get(srcId) : nullptr)
    {
        auto settings = workspaceSettings();
        const QVariantList list = loadTransforms(settings);
        for (const QVariant &v : list)
        {
            const auto spec = ChannelTransformSpec::fromJson(QJsonObject::fromVariantMap(v.toMap()));
            if (spec.origin == src->origin && spec.table == table && spec.column == column)
            {
                transformId = spec.transform.value(QStringLiteral("descriptorId")).toString();
                break;
            }
        }
    }

    QVariantList ts, vs;
    for (int i = 0; i < channel->size(); ++i)
    {
        ts.append(channel->time.at(i));
        vs.append(channel->value.at(i));
    }
    QVariantMap out{{QStringLiteral("ok"), true},
                    {QStringLiteral("dataset"), dsId},
                    {QStringLiteral("table"), table},
                    {QStringLiteral("column"), column},
                    {QStringLiteral("count"), channel->size()},
                    {QStringLiteral("t"), ts},
                    {QStringLiteral("v"), vs}};
    if (!transformId.isEmpty())
        out.insert(QStringLiteral("transform"), transformId);
    return out;
}

// data.export：老 data.export 是 CSV 导出的通用入口，新侧统一到 data.export.csv（别名）。
QVariant executeExport(const instantiation::ServicesAccessor &accessor, const QVariantMap &args)
{
    return executeCommandValue(QStringLiteral("data.export.csv"), args);
}

// data.marker：老 Luau Marker 规则引擎在 scripting 包（dataset 不能跨包链接）。
// 本命令把已登记的派生序列作为标记序列消费：code 参数指定派生名，产出 t/v 给画布标记层。
// 真正的 Luau 规则执行仍由 scripting 的 MarkerEngine 承担（plot.markers.set 命令面）。
QVariant executeMarker(const instantiation::ServicesAccessor &accessor, const QVariantMap &args)
{
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    if (!service)
        return QVariantMap{{QStringLiteral("ok"), false},
                           {QStringLiteral("error"), QStringLiteral("数据服务未初始化")}};
    const QString code = args.value(QStringLiteral("code")).toString();
    const QString name = args.value(QStringLiteral("name"), code).toString();
    // 先尝试 scripting 侧的 Luau marker 命令（若该贡献已加载）。
    if (!code.isEmpty())
    {
        const QVariant r = executeCommandValue(QStringLiteral("plot.markers.set"), args);
        if (!r.isNull() && r.toMap().value(QStringLiteral("ok"), true).toBool())
            return QVariantMap{{QStringLiteral("ok"), true}, {QStringLiteral("engine"), QStringLiteral("luau")}};
    }
    // 降级：从派生序列取标记值（dataset 内可实现，非 Luau 规则）。
    if (const auto *entry = service->derived().get(name))
    {
        const int n = qMin(entry->t.size(), entry->v.size());
        QVariantList ts, vs;
        for (int i = 0; i < n; ++i)
        {
            ts.append(entry->t.at(i));
            vs.append(entry->v.at(i));
        }
        return QVariantMap{{QStringLiteral("ok"), true},   {QStringLiteral("engine"), QStringLiteral("derived")},
                           {QStringLiteral("name"), name}, {QStringLiteral("count"), n},
                           {QStringLiteral("t"), ts},      {QStringLiteral("v"), vs}};
    }
    return QVariantMap{
        {QStringLiteral("ok"), false},
        {QStringLiteral("error"), QStringLiteral("没有可用的标记源（Luau 规则引擎未加载或派生名不存在）")}};
}

// 数据源行卡片底色：比树底色略深，明暗主题自适应（取 base 向 text 混 6%）。
QColor sourceCardColor(const QPalette &pal)
{
    const QColor base = pal.color(QPalette::Base);
    const QColor text = pal.color(QPalette::Text);
    const auto mix = [](int a, int b) { return a + (b - a) * 6 / 100; };
    return QColor(mix(base.red(), text.red()), mix(base.green(), text.green()), mix(base.blue(), text.blue()));
}

// 状态底色（对齐老界面 loaded绿/live青/off灰的半透明叠加）。
QColor stateTint(const QString &stateLabel, const QPalette &pal)
{
    Q_UNUSED(pal);
    if (stateLabel == QStringLiteral("运行中"))
        return QColor(57, 197, 207); // 青
    if (stateLabel == QStringLiteral("已加载") || stateLabel == QStringLiteral("已暂停"))
        return QColor(126, 231, 135); // 绿
    if (stateLabel == QStringLiteral("错误"))
        return QColor(229, 72, 77); // 红
    return QColor(110, 125, 136);   // 灰/离线
}

// 只接管 kind=="source" 的节点自绘，其余交回基类，拖拽/选中/展开不受影响。
class SourceRowDelegate : public QStyledItemDelegate
{
public:
    explicit SourceRowDelegate(QObject *parent = nullptr) : QStyledItemDelegate(parent) {}

    QSize sizeHint(const QStyleOptionViewItem &opt, const QModelIndex &index) const override
    {
        if (index.data(kRoleNodeKind).toString() != QStringLiteral("source"))
            return QStyledItemDelegate::sizeHint(opt, index);
        QSize s = QStyledItemDelegate::sizeHint(opt, index);
        s.setHeight(qMax(s.height(), 40));
        return s;
    }

    void paint(QPainter *p, const QStyleOptionViewItem &opt, const QModelIndex &index) const override
    {
        if (index.data(kRoleNodeKind).toString() != QStringLiteral("source"))
        {
            QStyledItemDelegate::paint(p, opt, index);
            return;
        }
        const bool active = index.data(kRoleSourceActive).toBool();
        const QPalette &pal = opt.palette;
        const QColor card = sourceCardColor(pal);
        const QRect r = opt.rect;
        auto *view = qobject_cast<const QTreeWidget *>(parent());
        const int cardRight = (view ? view->viewport()->width() : r.right()) - 1;
        const int cardLeft = 0;

        p->save();
        p->fillRect(QRect(cardLeft, r.top(), cardRight - cardLeft, r.height()),
                    opt.state & QStyle::State_Selected ? pal.color(QPalette::Highlight).lighter(120) : card);
        if (!(opt.state & QStyle::State_Selected))
        {
            QColor tint = stateTint(index.data(Qt::UserRole).toString(), pal);
            tint.setAlpha(26);
            p->fillRect(QRect(cardLeft, r.top(), cardRight - cardLeft, r.height()), tint);
        }
        if (opt.state & QStyle::State_MouseOver)
        {
            QColor hover = pal.color(QPalette::Text);
            hover.setAlpha(14);
            p->fillRect(QRect(cardLeft, r.top(), cardRight - cardLeft, r.height()), hover);
        }
        // 激活源左侧竖条：语义 token 不可得时回落历史橙 #f2b134。
        if (active)
            p->fillRect(QRect(cardLeft, r.top(), 3, r.height()), QColor(QStringLiteral("#f2b134")));
        p->setPen(pal.color(QPalette::Mid));
        p->drawLine(cardLeft, r.bottom(), cardRight, r.bottom());

        const bool expanded = view && view->isExpanded(index);
        const bool hasChildren = index.model()->hasChildren(index);
        const int arrowX = cardLeft + 9;
        const int arrowY = r.top() + r.height() / 2;
        if (hasChildren)
        {
            p->setBrush(pal.color(QPalette::Text));
            p->setPen(Qt::NoPen);
            if (expanded)
                p->drawPolygon(QPolygonF(
                    {QPointF(arrowX - 3, arrowY - 2), QPointF(arrowX + 4, arrowY - 2), QPointF(arrowX, arrowY + 3)}));
            else
                p->drawPolygon(QPolygonF(
                    {QPointF(arrowX - 2, arrowY - 4), QPointF(arrowX - 2, arrowY + 4), QPointF(arrowX + 4, arrowY)}));
        }

        const QString text = index.data(Qt::DisplayRole).toString();
        const int sep = text.indexOf(QLatin1Char('\n'));
        const QString name = sep < 0 ? text : text.left(sep);
        const QString meta = sep < 0 ? QString() : text.mid(sep + 1);
        const bool live = index.data(kRoleSourceKind).toString() == QStringLiteral("live");
        const int iconZone = live ? 70 : 48;
        const int left = cardLeft + (hasChildren ? 22 : 8);
        const int textW = qMax(10, cardRight - left - iconZone);
        QFont nameFont = opt.font;
        nameFont.setPixelSize(12);
        QFont metaFont = opt.font;
        metaFont.setPixelSize(10);
        p->setFont(nameFont);
        p->setPen(pal.color(QPalette::Text));
        p->drawText(QRect(left, r.top() + 2, textW, 16),
                    Qt::AlignLeft | Qt::AlignVCenter | Qt::TextElideMode::ElideRight, name);
        if (!meta.isEmpty())
        {
            p->setFont(metaFont);
            p->setPen(pal.color(QPalette::Text).lighter(155));
            p->drawText(QRect(left, r.top() + 18, textW, 14),
                        Qt::AlignLeft | Qt::AlignVCenter | Qt::TextElideMode::ElideRight, meta);
        }

        const int iconY = r.top() + (r.height() - 16) / 2;
        auto drawIcon = [&](const char *path, int x) {
            const QIcon ic(QString::fromLatin1(path));
            if (!ic.isNull())
                ic.paint(p, QRect(cardRight - iconZone + x, iconY, 16, 16));
        };
        if (live)
        {
            const bool paused = index.data(Qt::UserRole).toString() == QStringLiteral("已暂停");
            drawIcon(paused ? ":/icons/play.svg" : ":/icons/pause.svg", 4);
            drawIcon(":/icons/settings.svg", 26);
            drawIcon(":/icons/trash.svg", 48);
        }
        else
        {
            drawIcon(":/icons/settings.svg", 4);
            drawIcon(":/icons/trash.svg", 26);
        }
        p->restore();
    }
};

enum class SourceRowAction
{
    Config,
    Remove,
    PauseResume
};

// 列节点可拖拽：只发 ChannelMime 逻辑标识，不暴露 Dataset 内部结构。
class ChannelTreeWidget : public QTreeWidget
{
public:
    explicit ChannelTreeWidget(QWidget *parent = nullptr) : QTreeWidget(parent) {}

    std::function<void(int, SourceRowAction)> onRowAction;

protected:
    void mousePressEvent(QMouseEvent *e) override
    {
        if (e->button() == Qt::LeftButton && onRowAction)
        {
            QTreeWidgetItem *item = itemAt(e->pos());
            if (item && item->data(0, kRoleNodeKind).toString() == QStringLiteral("source"))
            {
                const QRect row = visualRect(indexFromItem(item));
                const int cardRight = viewport()->width() - 1;
                const bool live = item->data(0, kRoleSourceKind).toString() == QStringLiteral("live");
                const int iconZone = live ? 70 : 48;
                const int iconY = row.top() + (row.height() - 16) / 2;
                const int sid = item->data(0, kRoleSourceId).toInt();
                const int cfgOff = live ? 26 : 4;
                const int delOff = live ? 48 : 26;
                if (live && QRect(cardRight - iconZone + 4, iconY, 16, 16).contains(e->pos()))
                {
                    onRowAction(sid, SourceRowAction::PauseResume);
                    return;
                }
                if (QRect(cardRight - iconZone + cfgOff, iconY, 16, 16).contains(e->pos()))
                {
                    onRowAction(sid, SourceRowAction::Config);
                    return;
                }
                if (QRect(cardRight - iconZone + delOff, iconY, 16, 16).contains(e->pos()))
                {
                    onRowAction(sid, SourceRowAction::Remove);
                    return;
                }
            }
        }
        QTreeWidget::mousePressEvent(e);
    }

    void startDrag(Qt::DropActions supportedActions) override
    {
        QTreeWidgetItem *item = currentItem();
        if (!item)
            return;
        const QVariant dsId = item->data(0, kRoleDatasetId);
        const QVariant table = item->data(0, kRoleTable);
        const QVariant column = item->data(0, kRoleColumn);
        if (!dsId.isValid() || !table.isValid() || !column.isValid())
            return;
        auto *mime = new QMimeData;
        mime->setData(QString::fromLatin1(dataset::channel_mime::type()),
                      dataset::channel_mime::encode(dsId.toInt(), table.toString(), column.toString()).toUtf8());
        mime->setText(table.toString() + QLatin1Char('.') + column.toString());
        auto *drag = new QDrag(this);
        drag->setMimeData(mime);
        drag->exec(supportedActions, Qt::CopyAction);
    }
};

// 数据集树 widget：数据源为顶层（每行一个源），展开直接是表/列；dataset 层 UI 透明化。
// 对位老 DataManagerPanel 的完整能力，数据来源为构造注入的 IDataService（不依赖老 AppContext）。
class DataSourceTreeWidget : public QWidget
{
public:
    DataSourceTreeWidget(workbench::IEditorService *editors, ::nextpilot::plotscope::data::IDataService *service,
                         QWidget *parent)
        : QWidget(parent), m_editors(editors), m_service(service), m_tree(nullptr), m_filter(nullptr),
          m_srcCount(nullptr), m_empty(nullptr)
    {
        auto *lay = new QVBoxLayout(this);
        lay->setContentsMargins(0, 0, 0, 0);
        lay->setSpacing(0);

        // 标题行：源计数（左侧 section header 已给标题，避免重复）。
        auto *headerRow = new QWidget(this);
        auto *headerLay = new QHBoxLayout(headerRow);
        headerLay->setContentsMargins(8, 6, 8, 4);
        headerLay->addStretch(1);
        m_srcCount = new QLabel(QStringLiteral("0 源 · 0 已连接"), headerRow);
        m_srcCount->setObjectName(QStringLiteral("textDim"));
        headerLay->addWidget(m_srcCount);
        lay->addWidget(headerRow);

        // chip：字段 / 参数 / 消息（对齐老界面隐藏，保留能力与测试入口）。
        auto *chipHost = new QWidget(this);
        auto *chipLay = new QHBoxLayout(chipHost);
        chipLay->setContentsMargins(6, 2, 6, 2);
        chipLay->setSpacing(4);
        const QString chipQss = QStringLiteral(
            "QToolButton#sourceChip{background:palette(button);border:1px solid palette(mid);border-radius:9px;"
            "color:palette(button-text);font-size:11px;padding:2px 8px;}"
            "QToolButton#sourceChip:checked{background:palette(highlight);color:palette(highlighted-text);}");
        const char *chipLabels[3] = {"字段 0", "参数 0", "消息 0"};
        for (int i = 0; i < 3; ++i)
        {
            auto *chip = new QToolButton(chipHost);
            chip->setCheckable(true);
            chip->setChecked(i == 0);
            chip->setText(QString::fromLatin1(chipLabels[i]));
            chip->setObjectName(QStringLiteral("sourceChip"));
            chip->setStyleSheet(chipQss);
            chip->setProperty("chipIndex", i);
            m_chips[i] = chip;
            chipLay->addWidget(chip, 1);
            connect(chip, &QToolButton::clicked, this, [this, i] { selectChip(i); });
        }
        chipHost->hide();
        lay->addWidget(chipHost);

        m_filter = new QLineEdit(this);
        m_filter->setPlaceholderText(QStringLiteral("搜索字段 / 参数 / 消息"));
        m_filter->setClearButtonEnabled(true);
        m_filter->setObjectName(QStringLiteral("searchBox"));
        m_filter->setFixedHeight(30);
        const QIcon searchIcon(QStringLiteral(":/icons/search.svg"));
        if (!searchIcon.isNull())
            m_filter->addAction(searchIcon, QLineEdit::LeadingPosition);
        lay->addWidget(m_filter);
        connect(m_filter, &QLineEdit::textChanged, this, &DataSourceTreeWidget::applyFilter);

        m_tree = new ChannelTreeWidget(this);
        m_tree->header()->hide();
        m_tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
        m_tree->setItemDelegate(new SourceRowDelegate(m_tree));
        m_tree->setDragEnabled(true);
        m_tree->setDragDropMode(QAbstractItemView::DragOnly);
        m_tree->setDefaultDropAction(Qt::CopyAction);
        m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
        m_tree->setIndentation(14);
        m_tree->setObjectName(QStringLiteral("dataSourceTree"));
        static_cast<ChannelTreeWidget *>(m_tree)->onRowAction = [this](int sourceId, SourceRowAction action) {
            onSourceRowAction(sourceId, action);
        };
        lay->addWidget(m_tree, 1);

        // 空态：无源时显示提示。
        m_empty = new QWidget(this);
        m_empty->setObjectName(QStringLiteral("dataEmptyState"));
        auto *emptyLay = new QVBoxLayout(m_empty);
        emptyLay->setAlignment(Qt::AlignCenter);
        auto *emptyHint = new QLabel(QStringLiteral("还没有数据源\n打开飞行日志，或连接一个数据源开始分析"), m_empty);
        emptyHint->setAlignment(Qt::AlignCenter);
        emptyHint->setWordWrap(true);
        emptyHint->setObjectName(QStringLiteral("textDim"));
        emptyLay->addWidget(emptyHint);

        auto *openBtn = new QPushButton(QStringLiteral("打开数据文件…"), m_empty);
        openBtn->setObjectName(QStringLiteral("dataOpenFile"));
        connect(openBtn, &QPushButton::clicked, this, [] { executeIfRegistered(kCmdLoadPick); });
        emptyLay->addWidget(openBtn);

        auto *recentBtn = new QPushButton(QStringLiteral("最近文件…"), m_empty);
        recentBtn->setObjectName(QStringLiteral("dataRecentFiles"));
        connect(recentBtn, &QPushButton::clicked, this, [this] { showRecentFilesMenu(QCursor::pos()); });
        emptyLay->addWidget(recentBtn);

        auto *liveBtn = new QPushButton(QStringLiteral("连接实时数据源（UDP）…"), m_empty);
        liveBtn->setObjectName(QStringLiteral("dataLiveConnect"));
        connect(liveBtn, &QPushButton::clicked, this, [] { executeIfRegistered(kCmdLiveConnect); });
        emptyLay->addWidget(liveBtn);
        lay->addWidget(m_empty, 1);

        // 底部状态条：live 绿点 + record 红点（对位老面板 updateLiveStatus）。
        m_liveStatus = new QLabel(this);
        m_liveStatus->setTextFormat(Qt::RichText);
        m_liveStatus->setObjectName(QStringLiteral("textDim"));
        m_liveStatus->setContentsMargins(8, 2, 8, 2);
        m_liveStatus->hide();
        lay->addWidget(m_liveStatus);
        auto *statusTimer = new QTimer(this);
        statusTimer->setInterval(1000);
        connect(statusTimer, &QTimer::timeout, this, &DataSourceTreeWidget::refreshStatus);
        statusTimer->start();
        refreshStatus();

        connect(m_tree, &QTreeWidget::itemDoubleClicked, this, &DataSourceTreeWidget::onDoubleClicked);
        connect(m_tree, &QTreeWidget::itemClicked, this, &DataSourceTreeWidget::onClicked);
        connect(m_tree, &QTreeWidget::customContextMenuRequested, this, &DataSourceTreeWidget::onContextMenu);

        // 数据在运行期增删，树随数据中枢变化重建；context 用本 widget，销毁自动断连。
        if (auto *service = m_service)
        {
            auto *sources = &service->sources();
            connect(sources, &dataset::SourceRegistry::sourceAdded, this, [this](int) { rebuildTree(); });
            connect(sources, &dataset::SourceRegistry::sourceRemoved, this, [this](int) { rebuildTree(); });
            connect(sources, &dataset::SourceRegistry::sourceChanged, this, [this](int) { rebuildTree(); });
            auto *datasets = &service->datasets();
            connect(datasets, &dataset::DatasetRegistry::datasetAdded, this, [this](DatasetId) { rebuildTree(); });
            connect(datasets, &dataset::DatasetRegistry::datasetRemoved, this, [this](DatasetId) { rebuildTree(); });
        }

        rebuildTree();
    }

    // ---- 诊断/测试入口（契约对齐老面板）----
    int sourceNodeCount() const { return m_tree->topLevelItemCount(); }
    int paramRowCount() const { return m_paramCount; }
    int msgRowCount() const { return m_msgCount; }
    int activeChip() const { return m_shownChip; }
    QString chipText(int index) const
    {
        return (index >= 0 && index < 3 && m_chips[index]) ? m_chips[index]->text() : QString();
    }
    QString sourceStateText(int row) const
    {
        QTreeWidgetItem *src = m_tree->topLevelItem(row);
        return src ? src->data(0, Qt::UserRole).toString() : QString();
    }
    void showChip(int chip) { selectChip(chip); }

private:
    // 状态条：live 绿点（会话/包数）+ record 红点（格式/字节数），走命令面读取。
    void refreshStatus()
    {
        if (!m_liveStatus)
            return;
        QString text;
        const QVariantList liveRows = executeCommandValue(kCmdLiveStats).toList();
        if (!liveRows.isEmpty())
        {
            const QVariantMap m = liveRows.first().toMap();
            text += QStringLiteral("<span style=\"color:#2e7d32;font-weight:600\">\u25CF</span> %1 · %2 包")
                        .arg(m.value(QStringLiteral("name"), QStringLiteral("live")).toString().toHtmlEscaped())
                        .arg(m.value(QStringLiteral("packets")).toLongLong());
        }
        const QVariantList recRows = executeCommandValue(kCmdRecordList).toList();
        for (const QVariant &v : recRows)
        {
            const QVariantMap m = v.toMap();
            if (!m.value(QStringLiteral("open")).toBool())
                continue;
            text += QStringLiteral(" <span style=\"color:#d9363e;font-weight:600\">\u25CF</span> %1/%2 %3 KB")
                        .arg(m.value(QStringLiteral("format")).toString().toHtmlEscaped(),
                             m.value(QStringLiteral("backend")).toString().toHtmlEscaped())
                        .arg(double(m.value(QStringLiteral("bytes")).toLongLong()) / 1024.0, 0, 'f', 1);
        }
        if (text.isEmpty())
        {
            m_liveStatus->hide();
            return;
        }
        m_liveStatus->setText(text);
        m_liveStatus->show();
    }

    void rebuildTree()
    {
        const bool blocked = m_tree->blockSignals(true);
        m_tree->clear();
        rebuildChips();

        auto *service = m_service;
        if (!service)
        {
            m_tree->blockSignals(blocked);
            updateEmptyState();
            return;
        }
        auto &sources = service->sources();
        auto &datasets = service->datasets();

        int connected = 0;
        for (int sid : sources.ids())
        {
            const DataSourceInfo *ci = sources.get(sid);
            if (ci && ci->state != SourceState::Opening && ci->state != SourceState::Error)
                ++connected;
        }
        m_srcCount->setText(QStringLiteral("%1 源 · %2 已连接").arg(sources.count()).arg(connected));

        for (int sid : sources.ids())
        {
            const DataSourceInfo *info = sources.get(sid);
            if (!info)
                continue;

            auto *srcItem = new QTreeWidgetItem(m_tree);
            const QString srcName = info->name.isEmpty() ? QFileInfo(info->origin).fileName() : info->name;
            int chCount = 0;
            for (int dsId : info->datasetIds)
                if (const Dataset *ds = datasets.get(dsId))
                    for (int t = 0; t < ds->tableCount(); ++t)
                        if (!isKeyValueTable(ds->table(t)))
                            chCount += ds->table(t)->columns.size();
            const QString srcMeta = QStringLiteral("%1 · %2 通道").arg(stateText(info->state)).arg(chCount);
            srcItem->setText(0, srcName + QLatin1Char('\n') + srcMeta);
            srcItem->setData(0, kRoleSourceId, sid);
            srcItem->setData(0, kRoleNodeKind, QStringLiteral("source"));
            srcItem->setData(0, kRoleSourceActive, sid == m_shownSourceId || m_shownSourceId < 0);
            srcItem->setData(0, kRoleSourceKind,
                             info->kind == SourceKind::Live     ? QStringLiteral("live")
                             : info->kind == SourceKind::Replay ? QStringLiteral("replay")
                             : info->kind == SourceKind::Stream ? QStringLiteral("stream")
                                                                : QStringLiteral("file"));
            srcItem->setData(0, Qt::UserRole, stateText(info->state));
            srcItem->setFirstColumnSpanned(true);

            if (m_shownChip == 0)
                buildFields(srcItem, *info, datasets);
            else if (m_shownChip == 1)
                buildParams(srcItem, *info, datasets);
            else
                buildMessages(srcItem, *info, datasets);

            srcItem->setExpanded(sid == m_shownSourceId || m_shownSourceId < 0);
        }
        m_tree->blockSignals(blocked);
        applyFilter();
        updateEmptyState();
    }

    void buildFields(QTreeWidgetItem *srcItem, const DataSourceInfo &info, dataset::DatasetRegistry &datasets)
    {
        struct FieldTable
        {
            int dsId;
            const Table *table;
        };
        QList<FieldTable> tables;
        for (int dsId : info.datasetIds)
        {
            const Dataset *ds = datasets.get(dsId);
            if (!ds)
                continue;
            for (int t = 0; t < ds->tableCount(); ++t)
            {
                const Table *table = ds->table(t);
                if (table && !isKeyValueTable(table))
                    tables.append({dsId, table});
            }
        }
        const bool flatten = tables.size() == 1;
        for (const FieldTable &ft : tables)
        {
            QTreeWidgetItem *owner = srcItem;
            if (!flatten)
            {
                auto *tItem = new QTreeWidgetItem(srcItem);
                tItem->setText(0, ft.table->name);
                const double span = (ft.table->lastTimeNs - ft.table->firstTimeNs) / 1000000000.0;
                tItem->setText(1, QStringLiteral("%1 行 · %2 s").arg(ft.table->rows).arg(span, 0, 'f', 2));
                tItem->setData(0, kRoleTable, ft.table->name);
                tItem->setData(0, kRoleDatasetId, ft.dsId);
                tItem->setData(0, kRoleNodeKind, QStringLiteral("table"));
                tItem->setToolTip(0, QStringLiteral("数据集 #%1").arg(ft.dsId));
                tItem->setExpanded(true);
                owner = tItem;
            }
            for (const auto &col : ft.table->columns)
            {
                auto *cItem = new QTreeWidgetItem(owner);
                cItem->setText(0, col.name);
                cItem->setText(1, col.unit);
                cItem->setData(0, kRoleColumn, col.name);
                cItem->setData(0, kRoleTable, ft.table->name);
                cItem->setData(0, kRoleDatasetId, ft.dsId);
                cItem->setData(0, kRoleNodeKind, QStringLiteral("column"));
                cItem->setFlags(cItem->flags() | Qt::ItemIsDragEnabled);
                cItem->setToolTip(0, QStringLiteral("拖到画布即可绘制 %1.%2").arg(ft.table->name, col.name));
            }
        }
    }

    void buildParams(QTreeWidgetItem *srcItem, const DataSourceInfo &info, dataset::DatasetRegistry &datasets)
    {
        for (int dsId : info.datasetIds)
        {
            const Dataset *ds = datasets.get(dsId);
            if (!ds)
                continue;
            for (int t = 0; t < ds->tableCount(); ++t)
            {
                const Table *tbl = ds->table(t);
                if (!tbl || !isKeyValueTable(tbl))
                    continue;
                if (!(tbl->name.contains(QStringLiteral("param"), Qt::CaseInsensitive) ||
                      tbl->name.contains(QStringLiteral("fact"), Qt::CaseInsensitive)))
                    continue;
                auto *pItem = new QTreeWidgetItem(srcItem);
                pItem->setText(0, tbl->name);
                pItem->setText(1, QStringLiteral("%1 项").arg(tbl->rows));
                pItem->setData(0, kRoleNodeKind, QStringLiteral("param"));
                pItem->setData(0, kRoleDatasetId, dsId);
                pItem->setData(0, kRoleTable, tbl->name);
                pItem->setFlags(pItem->flags() & ~Qt::ItemIsDragEnabled);

                QStringList textCols;
                for (const auto &tc : tbl->columns)
                    if (tc.type == dataset::ValueType::Text)
                        textCols << tc.name;
                if (textCols.isEmpty())
                    continue;
                QStringList keys, vals;
                const int nKeys = ds->readTextRows(tbl->name, textCols.first(), 0, qMin(tbl->rows, 200), keys);
                if (textCols.size() > 1)
                    ds->readTextRows(tbl->name, textCols.at(1), 0, qMin(tbl->rows, 200), vals);
                for (int i = 0; i < nKeys; ++i)
                {
                    auto *rItem = new QTreeWidgetItem(pItem);
                    rItem->setText(0, keys.at(i));
                    const QString v = i < vals.size() ? vals.at(i) : QString();
                    rItem->setText(1, v.isEmpty() ? QStringLiteral("—") : v);
                    rItem->setData(0, kRoleNodeKind, QStringLiteral("param-row"));
                    rItem->setData(0, kRoleDatasetId, dsId);
                    rItem->setFlags(rItem->flags() & ~Qt::ItemIsDragEnabled);
                }
                if (tbl->rows > nKeys)
                {
                    auto *more = new QTreeWidgetItem(pItem);
                    more->setText(0, QStringLiteral("…另有 %1 项（展开上限 200）").arg(tbl->rows - nKeys));
                    more->setData(0, kRoleNodeKind, QStringLiteral("param-more"));
                    more->setFlags(more->flags() & ~Qt::ItemIsDragEnabled & ~Qt::ItemIsSelectable);
                }
                pItem->setExpanded(tbl->rows <= 200);
            }
        }
    }

    void buildMessages(QTreeWidgetItem *srcItem, const DataSourceInfo &info, dataset::DatasetRegistry &datasets)
    {
        for (int dsId : info.datasetIds)
        {
            const Dataset *ds = datasets.get(dsId);
            if (!ds)
                continue;
            for (int t = 0; t < ds->tableCount(); ++t)
            {
                const Table *tbl = ds->table(t);
                if (!tbl || tbl->rows <= 0 || isKeyValueTable(tbl))
                    continue;
                auto *mItem = new QTreeWidgetItem(srcItem);
                mItem->setText(0, tbl->name);
                mItem->setText(1, QStringLiteral("%1 字段 · %2 s")
                                      .arg(tbl->columns.size())
                                      .arg(tbl->firstTimeNs / 1000000000.0, 0, 'f', 2));
                mItem->setData(0, kRoleNodeKind, QStringLiteral("msg"));
                mItem->setData(0, kRoleDatasetId, dsId);
                mItem->setFlags(mItem->flags() & ~Qt::ItemIsDragEnabled);
            }
        }
    }

    void rebuildChips()
    {
        int nFields = 0, nParams = 0, nMsgs = 0;
        m_paramCount = 0;
        m_msgCount = 0;
        auto *service = m_service;
        if (service)
        {
            auto &sources = service->sources();
            auto &datasets = service->datasets();
            for (int sid : sources.ids())
            {
                const DataSourceInfo *info = sources.get(sid);
                if (!info)
                    continue;
                for (int dsId : info->datasetIds)
                {
                    const Dataset *ds = datasets.get(dsId);
                    if (!ds)
                        continue;
                    for (int t = 0; t < ds->tableCount(); ++t)
                    {
                        const Table *tbl = ds->table(t);
                        if (!tbl || tbl->rows <= 0)
                            continue;
                        if (isKeyValueTable(tbl))
                        {
                            if (tbl->name.contains(QStringLiteral("param"), Qt::CaseInsensitive) ||
                                tbl->name.contains(QStringLiteral("fact"), Qt::CaseInsensitive))
                            {
                                nParams += tbl->rows;
                                ++m_paramCount;
                            }
                            else
                            {
                                nMsgs += tbl->rows;
                                ++m_msgCount;
                            }
                        }
                        else
                            nFields += tbl->columns.size();
                    }
                }
            }
        }
        m_chips[0]->setText(QStringLiteral("字段 %1").arg(nFields));
        m_chips[1]->setText(QStringLiteral("参数 %1").arg(nParams));
        m_chips[2]->setText(QStringLiteral("消息 %1").arg(nMsgs));
        for (int i = 0; i < 3; ++i)
            m_chips[i]->setChecked(i == m_shownChip);
    }

    void selectChip(int chip)
    {
        if (chip == m_shownChip)
            return;
        m_shownChip = chip;
        rebuildTree();
    }

    void applyFilter()
    {
        const QString needle = m_filter->text().trimmed();
        const bool empty = needle.isEmpty();
        for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
        {
            QTreeWidgetItem *src = m_tree->topLevelItem(i);
            bool srcHit = false;
            for (int d = 0; d < src->childCount(); ++d)
            {
                QTreeWidgetItem *child = src->child(d);
                const bool tableSelfHit = child->text(0).contains(needle, Qt::CaseInsensitive);
                bool leafHitAny = false;
                for (int c = 0; c < child->childCount(); ++c)
                {
                    QTreeWidgetItem *leaf = child->child(c);
                    const bool hit = empty || leaf->text(0).contains(needle, Qt::CaseInsensitive);
                    leaf->setHidden(!hit);
                    leafHitAny = leafHitAny || hit;
                }
                const bool childHit = empty || tableSelfHit || leafHitAny;
                child->setHidden(!childHit);
                if (!empty && childHit)
                    child->setExpanded(true);
                srcHit = srcHit || childHit;
            }
            const bool nameHit = empty || src->text(0).contains(needle, Qt::CaseInsensitive);
            src->setHidden(!(srcHit || nameHit));
        }
    }

    void updateEmptyState()
    {
        auto *service = m_service;
        const bool hasSource = service && service->sources().count() > 0;
        m_tree->setVisible(hasSource);
        m_empty->setVisible(!hasSource);
    }

    void onDoubleClicked(QTreeWidgetItem *item, int)
    {
        if (!item)
            return;
        const QVariant dsId = item->data(0, kRoleDatasetId);
        const QVariant table = item->data(0, kRoleTable);
        const QVariant column = item->data(0, kRoleColumn);
        if (!dsId.isValid() || !table.isValid() || !column.isValid())
            return;
        // 双击列 = 激活通道：按 VSCode 契约走命令面（未注册则降级为直接开表）。
        QVariantMap args;
        args.insert(QStringLiteral("dataset"), dsId);
        args.insert(QStringLiteral("table"), table);
        args.insert(QStringLiteral("column"), column);
        if (executeIfRegistered(kCmdActivateChannel, args))
            return;
        executeCommandValue(QStringLiteral("data.table.open"),
                            {{QStringLiteral("id"), dsId.toInt()}, {QStringLiteral("table"), table.toString()}});
    }

    void onClicked(QTreeWidgetItem *item, int col)
    {
        if (!item || col != 0)
            return;
        const QVariant sid = item->data(0, kRoleSourceId);
        if (!sid.isValid())
            return;
        const int sourceId = sid.toInt();
        if (sourceId != m_shownSourceId)
        {
            m_shownSourceId = sourceId;
            rebuildTree();
        }
    }

    void showRecentFilesMenu(const QPoint &globalPos)
    {
        const QStringList files = executeCommandValue(kCmdRecent).toStringList();
        if (files.isEmpty())
        {
            QMessageBox::information(this, QStringLiteral("最近文件"), QStringLiteral("暂无最近文件"));
            return;
        }
        QMenu menu(this);
        for (const QString &path : files)
        {
            QAction *a = menu.addAction(QFileInfo(path).fileName());
            a->setToolTip(path);
            a->setData(path);
        }
        QAction *chosen = menu.exec(globalPos);
        if (!chosen)
            return;
        QVariantMap args;
        args.insert(QStringLiteral("path"), chosen->data().toString());
        executeIfRegistered(kCmdLoad, args);
    }

    void onContextMenu(const QPoint &pos)
    {
        QTreeWidgetItem *item = m_tree->itemAt(pos);
        if (!item)
            return;
        const QPoint global = m_tree->viewport()->mapToGlobal(pos);
        const QString kind = item->data(0, kRoleNodeKind).toString();
        const QVariant sid = item->data(0, kRoleSourceId);

        if (sid.isValid() && kind == QStringLiteral("source"))
        {
            auto *service = m_service;
            const DataSourceInfo *info = service ? service->sources().get(sid.toInt()) : nullptr;
            const bool isLive = info && (info->kind == SourceKind::Live || info->kind == SourceKind::Stream);
            const bool paused = info && info->state == SourceState::Paused;

            QMenu menu(this);
            QAction *rename = menu.addAction(QStringLiteral("重命名…"));
            QAction *toggle =
                isLive ? menu.addAction(paused ? QStringLiteral("继续接收") : QStringLiteral("暂停接收")) : nullptr;
            QAction *reloadAct = menu.addAction(QStringLiteral("重载数据源"));
            QAction *infoAct = menu.addAction(QStringLiteral("数据源信息…"));
            QAction *exportAct = menu.addAction(QStringLiteral("导出数据集 CSV…"));
            // 整源快照：老面板「导出全部表」两形态（每表一 sheet 的 xlsx / 每表一文件的 csv 目录）。
            QMenu *exportAll = menu.addMenu(QStringLiteral("导出全部表"));
            QAction *exportXlsxAct = exportAll->addAction(QStringLiteral("Excel 工作簿（.xlsx）…"));
            QAction *exportDirAct = exportAll->addAction(QStringLiteral("CSV 目录（每表一个文件）…"));
            QAction *clearCacheAct = menu.addAction(QStringLiteral("清除解析缓存"));
            QAction *activeAct = menu.addAction(QStringLiteral("设为活动数据源"));
            QAction *settingsAct = menu.addAction(QStringLiteral("数据设置…"));
            QMenu *alignMenu = menu.addMenu(QStringLiteral("时间对齐"));
            QAction *alBase = alignMenu->addAction(QStringLiteral("设为时间基准（清零偏移）"));
            QAction *alStart = alignMenu->addAction(QStringLiteral("起点对齐到基准"));
            QAction *alEnd = alignMenu->addAction(QStringLiteral("终点对齐到基准"));
            QAction *alCenter = alignMenu->addAction(QStringLiteral("中点对齐到基准"));
            QAction *alReset = alignMenu->addAction(QStringLiteral("重置偏移"));
            QMenu *recordMenu = menu.addMenu(QStringLiteral("录制（sink）"));
            QAction *recordStart = recordMenu->addAction(QStringLiteral("开始录制…"));
            QAction *recordStop = recordMenu->addAction(QStringLiteral("停止全部录制"));
            menu.addSeparator();
            QAction *remove = menu.addAction(QStringLiteral("移除数据源"));
            QAction *removeAll = menu.addAction(QStringLiteral("移除全部数据源"));

            QAction *chosen = menu.exec(global);
            QVariantMap args;
            args.insert(QStringLiteral("id"), sid.toInt());
            if (chosen == reloadAct)
            {
                executeIfRegistered(kCmdReload, args);
            }
            else if (chosen == rename)
            {
                const QString name =
                    QInputDialog::getText(this, QStringLiteral("重命名数据源"), QStringLiteral("名称:"),
                                          QLineEdit::Normal, info ? info->name : QString());
                if (!name.isEmpty())
                {
                    args.insert(QStringLiteral("name"), name);
                    executeIfRegistered(kCmdRenameSource, args);
                }
            }
            else if (chosen == toggle && toggle)
            {
                executeIfRegistered(paused ? kCmdResumeSource : kCmdPauseSource, args);
            }
            else if (chosen == infoAct)
            {
                // 1:1 复刻老属性面板 Source provider：完整属性表对话框（对位原 QMessageBox 简版）。
                QVariantMap propArgs = args;
                propArgs.insert(QStringLiteral("nodeKind"), QStringLiteral("source"));
                propArgs.insert(QStringLiteral("interactive"), true);
                executeCommandValue(kCmdSourceProperties, propArgs);
            }
            else if (chosen == exportAct)
            {
                // 导出该源关联的数据集（逐表 CSV 到用户选的目录）。
                if (info && !info->datasetIds.isEmpty())
                {
                    QVariantMap expArgs;
                    expArgs.insert(QStringLiteral("id"), info->datasetIds.first());
                    executeCommandValue(kCmdExportCsv, expArgs);
                }
            }
            else if (chosen == remove)
            {
                executeIfRegistered(kCmdRemoveSource, args);
            }
            else if (chosen == removeAll)
            {
                executeIfRegistered(kCmdRemoveAll);
            }
            else if (chosen == clearCacheAct)
            {
                executeIfRegistered(kCmdClearCache);
            }
            else if (chosen == exportXlsxAct || chosen == exportDirAct)
            {
                if (info && !info->datasetIds.isEmpty())
                {
                    const bool xlsx = chosen == exportXlsxAct;
                    QString target;
                    if (xlsx)
                    {
                        target = QFileDialog::getSaveFileName(this, QStringLiteral("导出全部表到 Excel"),
                                                              QFileInfo(info->name).completeBaseName() +
                                                                  QStringLiteral(".xlsx"),
                                                              QStringLiteral("Excel 工作簿 (*.xlsx)"));
                        if (!target.isEmpty() && !target.endsWith(QStringLiteral(".xlsx"), Qt::CaseInsensitive))
                            target += QStringLiteral(".xlsx");
                    }
                    else
                    {
                        target = QFileDialog::getExistingDirectory(this, QStringLiteral("导出全部表"),
                                                                   QFileInfo(info->name).completeBaseName());
                    }
                    if (!target.isEmpty())
                    {
                        QVariantMap expArgs;
                        expArgs.insert(QStringLiteral("datasets"), QVariantList{info->datasetIds.first()});
                        expArgs.insert(QStringLiteral("format"), xlsx ? QStringLiteral("xlsx") : QStringLiteral("csv"));
                        expArgs.insert(QStringLiteral("path"), target);
                        const QVariantMap result = executeCommandValue(kCmdExportSnapshot, expArgs).toMap();
                        if (!result.value(QStringLiteral("ok"), false).toBool())
                            QMessageBox::warning(this, QStringLiteral("导出失败"),
                                                 result.value(QStringLiteral("error")).toString());
                        else
                            QMessageBox::information(this, QStringLiteral("导出完成"),
                                                     QStringLiteral("%1 张表 · %2 行 → %3")
                                                         .arg(result.value(QStringLiteral("table_count")).toInt())
                                                         .arg(result.value(QStringLiteral("rows")).toLongLong())
                                                         .arg(target));
                    }
                }
            }
            else if (chosen == activeAct)
            {
                m_shownSourceId = sid.toInt();
                rebuildTree();
            }
            else if (chosen == settingsAct)
            {
                executeIfRegistered(kCmdOpenSettings);
            }
            else if (chosen == alBase || chosen == alStart || chosen == alEnd || chosen == alCenter ||
                     chosen == alReset)
            {
                // 源级时间对齐：老 data.time.align 五模式 1:1 迁移，命令算偏移后经 plot.offset.set 推画布。
                QVariantMap alignArgs;
                if (chosen == alBase)
                    alignArgs.insert(QStringLiteral("mode"), QStringLiteral("base"));
                else if (chosen == alStart)
                    alignArgs.insert(QStringLiteral("mode"), QStringLiteral("start"));
                else if (chosen == alEnd)
                    alignArgs.insert(QStringLiteral("mode"), QStringLiteral("end"));
                else if (chosen == alCenter)
                    alignArgs.insert(QStringLiteral("mode"), QStringLiteral("center"));
                else
                    alignArgs.insert(QStringLiteral("mode"), QStringLiteral("reset"));
                alignArgs.insert(QStringLiteral("source"), sid.toInt());
                const QVariantMap r = executeCommandValue(kCmdTimeAlign, alignArgs).toMap();
                if (!r.value(QStringLiteral("ok"), false).toBool())
                    QMessageBox::information(this, QStringLiteral("时间对齐"),
                                             r.value(QStringLiteral("error")).toString());
            }
            else if (chosen == recordStart)
            {
                executeIfRegistered(kCmdRecordStart); // 无参数 → 弹录制配置对话框
            }
            else if (chosen == recordStop)
            {
                executeIfRegistered(kCmdRecordStop); // 无 id → 停全部
            }
            return;
        }

        if (kind == QStringLiteral("table"))
        {
            QMenu menu(this);
            QAction *viewTable = menu.addAction(QStringLiteral("查看数据表格"));
            QAction *expand = menu.addAction(QStringLiteral("展开数据列到画布（≤8 条）"));
            QAction *chosen = menu.exec(global);
            if (chosen == viewTable)
            {
                QVariantMap args;
                args.insert(QStringLiteral("id"), item->data(0, kRoleDatasetId));
                args.insert(QStringLiteral("table"), item->data(0, kRoleTable));
                executeCommandValue(kCmdOpenTable, args);
            }
            else if (chosen == expand)
            {
                QVariantMap args;
                args.insert(QStringLiteral("dataset"), item->data(0, kRoleDatasetId));
                args.insert(QStringLiteral("table"), item->data(0, kRoleTable));
                const QVariant r = executeCommandValue(kCmdExpandColumns, args);
                if (r.isNull() || !r.toMap().value(QStringLiteral("ok"), true).toBool())
                    QMessageBox::information(this, QStringLiteral("展开数据列"),
                                             QStringLiteral("画布未就绪或该表没有可画的数值列。"));
            }
            return;
        }

        if (kind == QStringLiteral("column"))
        {
            const int dsId = item->data(0, kRoleDatasetId).toInt();
            const QString table = item->data(0, kRoleTable).toString();
            const QString column = item->data(0, kRoleColumn).toString();

            // 分析命令的公共参数：dataset/table/column，所有派生/过滤/状态共用。
            auto baseArgs = [&] {
                QVariantMap a;
                a.insert(QStringLiteral("dataset"), dsId);
                a.insert(QStringLiteral("table"), table);
                a.insert(QStringLiteral("column"), column);
                return a;
            };

            QMenu menu(this);
            QAction *plot = menu.addAction(QStringLiteral("画到当前画布"));
            QAction *viewTable = menu.addAction(QStringLiteral("查看数据表格"));
            menu.addSeparator();

            // 派生：8 个内置配方（对位老面板「添加变换…」）。参数用对话框可编辑。
            QMenu *deriveMenu = menu.addMenu(QStringLiteral("派生列"));
            QList<QAction *> deriveActs;
            for (const DeriveRecipe &r : kDeriveRecipes)
            {
                QAction *a = deriveMenu->addAction(QString::fromUtf8(r.label));
                a->setData(QString::fromUtf8(r.id));
                deriveActs << a;
            }
            QAction *customDerive = menu.addAction(QStringLiteral("添加变换…"));
            QAction *filterAct = menu.addAction(QStringLiteral("过滤…"));
            QAction *stateAct = menu.addAction(QStringLiteral("状态视图"));
            QAction *derivesAct = menu.addAction(QStringLiteral("已派生通道…"));
            QAction *columnPropsAct = menu.addAction(QStringLiteral("属性…"));
            menu.addSeparator();
            QAction *overlayAct = menu.addAction(QStringLiteral("叠加全部同名通道…"));
            overlayAct->setToolTip(QStringLiteral("把其它源的的同名通道叠到当前画布，曲线名带源前缀"));
            QAction *compareAct = menu.addAction(QStringLiteral("对比同名通道…"));
            compareAct->setToolTip(QStringLiteral("只取两条、双色对比，并给出终点对齐的偏移建议"));

            QAction *chosen = menu.exec(global);
            if (chosen == plot || chosen == viewTable)
            {
                QVariantMap args = baseArgs();
                if (chosen == plot)
                    executeIfRegistered(kCmdActivateChannel, args);
                else
                {
                    QVariantMap tableArgs;
                    tableArgs.insert(QStringLiteral("id"), dsId);
                    tableArgs.insert(QStringLiteral("table"), table);
                    executeCommandValue(kCmdOpenTable, tableArgs);
                }
                return;
            }
            if (chosen == columnPropsAct)
            {
                // 1:1 复刻老属性面板 Column provider：字段详情对话框。
                QVariantMap args = baseArgs();
                args.insert(QStringLiteral("nodeKind"), QStringLiteral("column"));
                args.insert(QStringLiteral("column"), column);
                args.insert(QStringLiteral("interactive"), true);
                executeCommandValue(kCmdSourceProperties, args);
                return;
            }
            if (chosen == overlayAct || chosen == compareAct)
            {
                QVariantMap args = baseArgs();
                const char *cmd = chosen == overlayAct ? kCmdOverlaySame : kCmdCompareSame;
                const QVariant r = executeCommandValue(cmd, args);
                if (r.isNull() || !r.toMap().value(QStringLiteral("ok"), true).toBool())
                    QMessageBox::information(this, QStringLiteral("同名通道"),
                                             QStringLiteral("画布未就绪，或没有其它源的同名通道可比。"));
                return;
            }
            // 内置配方：直接带默认参数下发 data.derive。
            for (QAction *a : deriveActs)
            {
                if (chosen != a)
                    continue;
                QVariantMap args = baseArgs();
                args.insert(QStringLiteral("filter"), a->data().toString());
                // 用配方表里的默认参数（如 scale 的缩放/偏移、滑动窗口）。
                for (const DeriveRecipe &r : kDeriveRecipes)
                    if (a->data().toString() == QLatin1String(r.id))
                    {
                        QJsonParseError e;
                        const QJsonObject p = QJsonDocument::fromJson(QByteArray(r.params), &e).object();
                        args.insert(QStringLiteral("params"), p);
                        break;
                    }
                executeCommandValue(kCmdDerive, args);
                return;
            }
            if (chosen == customDerive)
            {
                // 重建老「统一变换编辑器」：minimal 同样是 Qt Widgets，可建对话框。
                QDialog dlg(this);
                dlg.setWindowTitle(QStringLiteral("变换编辑器 · %1.%2").arg(table, column));
                auto *lay = new QFormLayout(&dlg);
                auto *op = new QComboBox(&dlg);
                for (const DeriveRecipe &r : kDeriveRecipes)
                    op->addItem(QString::fromUtf8(r.label), QString::fromUtf8(r.id));
                auto *scale = new QDoubleSpinBox(&dlg);
                scale->setDecimals(4);
                scale->setRange(-1e9, 1e9);
                scale->setValue(1.0);
                auto *offset = new QDoubleSpinBox(&dlg);
                offset->setDecimals(4);
                offset->setRange(-1e9, 1e9);
                auto *window = new QSpinBox(&dlg);
                window->setRange(1, 100000);
                window->setValue(10);
                lay->addRow(QStringLiteral("算子"), op);
                lay->addRow(QStringLiteral("缩放"), scale);
                lay->addRow(QStringLiteral("偏移"), offset);
                lay->addRow(QStringLiteral("窗口"), window);
                auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
                lay->addRow(buttons);
                QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
                QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
                if (dlg.exec() != QDialog::Accepted)
                    return;
                const QString filterId = op->currentData().toString();
                QJsonObject params;
                if (filterId == QLatin1String("scale"))
                {
                    params.insert(QStringLiteral("value_scale"), scale->value());
                    params.insert(QStringLiteral("value_offset"), offset->value());
                }
                else if (filterId.startsWith(QLatin1String("moving")))
                    params.insert(QStringLiteral("window"), window->value());
                QVariantMap args = baseArgs();
                args.insert(QStringLiteral("filter"), filterId);
                args.insert(QStringLiteral("params"), params);
                executeCommandValue(kCmdDerive, args);
                return;
            }
            if (chosen == filterAct)
            {
                // 重建老「过滤器编辑器」：选算子 + 参数，走同一派生内核（只读叠加）。
                QDialog dlg(this);
                dlg.setWindowTitle(QStringLiteral("过滤器 · %1.%2").arg(table, column));
                auto *lay = new QFormLayout(&dlg);
                auto *op = new QComboBox(&dlg);
                for (const DeriveRecipe &r : kDeriveRecipes)
                    op->addItem(QString::fromUtf8(r.label), QString::fromUtf8(r.id));
                auto *window = new QSpinBox(&dlg);
                window->setRange(1, 100000);
                window->setValue(10);
                lay->addRow(QStringLiteral("过滤器"), op);
                lay->addRow(QStringLiteral("窗口"), window);
                auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
                lay->addRow(buttons);
                QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
                QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
                if (dlg.exec() != QDialog::Accepted)
                    return;
                const QString filterId = op->currentData().toString();
                QJsonObject params;
                if (filterId.startsWith(QLatin1String("moving")))
                    params.insert(QStringLiteral("window"), window->value());
                QVariantMap args = baseArgs();
                args.insert(QStringLiteral("filter"), filterId);
                args.insert(QStringLiteral("params"), params);
                args.insert(QStringLiteral("name"), QStringLiteral("%1.%2[filter:%3]").arg(table, column, filterId));
                executeCommandValue(kCmdFilter, args);
                return;
            }
            if (chosen == stateAct)
            {
                executeCommandValue(kCmdState, baseArgs());
                return;
            }
            if (chosen == derivesAct)
            {
                QVariantMap args = baseArgs();
                const QVariantList derived = executeCommandValue(kCmdDeriveList, args).toList();
                QMenu listMenu(this);
                QList<QAction *> removes;
                for (const QVariant &v : derived)
                {
                    const QVariantMap m = v.toMap();
                    QAction *a = listMenu.addAction(QStringLiteral("%1  (%2 点)")
                                                        .arg(m.value(QStringLiteral("name")).toString())
                                                        .arg(m.value(QStringLiteral("points")).toInt()));
                    a->setData(m.value(QStringLiteral("name")));
                    removes << a;
                }
                if (removes.isEmpty())
                    listMenu.addAction(QStringLiteral("（暂无派生通道）"))->setEnabled(false);
                else
                    listMenu.addSeparator();
                QAction *clearAll = listMenu.addAction(QStringLiteral("删除本列全部派生"));
                QAction *pick = listMenu.exec(global);
                if (pick == clearAll)
                {
                    args.insert(QStringLiteral("name"), QString());
                    executeIfRegistered(kCmdDeriveRemove, args);
                }
                else if (pick && removes.contains(pick))
                {
                    QVariantMap rmArgs = baseArgs();
                    rmArgs.insert(QStringLiteral("name"), pick->data().toString());
                    executeIfRegistered(kCmdDeriveRemove, rmArgs);
                }
            }
        }
    }

    void onSourceRowAction(int sourceId, SourceRowAction action)
    {
        auto *service = m_service;
        const DataSourceInfo *info = service ? service->sources().get(sourceId) : nullptr;
        if (action == SourceRowAction::PauseResume)
        {
            if (!info || info->kind != SourceKind::Live)
                return;
            QVariantMap args;
            args.insert(QStringLiteral("id"), sourceId);
            executeIfRegistered(info->state == SourceState::Paused ? kCmdResumeSource : kCmdPauseSource, args);
            return;
        }
        if (action == SourceRowAction::Remove)
        {
            QVariantMap args;
            args.insert(QStringLiteral("id"), sourceId);
            executeIfRegistered(kCmdRemoveSource, args);
        }
        // Config：文件源无独立解析选项，属于重操作；按命令面透出，注册了才生效。
    }

    workbench::IEditorService *m_editors = nullptr;
    ::nextpilot::plotscope::data::IDataService *m_service = nullptr;
    ChannelTreeWidget *m_tree = nullptr;
    QLineEdit *m_filter = nullptr;
    QLabel *m_srcCount = nullptr;
    QLabel *m_liveStatus = nullptr;
    QWidget *m_empty = nullptr;
    QToolButton *m_chips[3] = {nullptr, nullptr, nullptr};
    int m_shownSourceId = -1;
    int m_shownChip = 0;
    int m_paramCount = 0;
    int m_msgCount = 0;
};

nextpilot::plotscope::workbench::IViewContainer activityContainer()
{
    nextpilot::plotscope::workbench::IViewContainer c;
    c.id = QString::fromLatin1(kActivityId);
    c.title = QStringLiteral("数据");
    c.area = QStringLiteral("activitybar");
    c.icon = QStringLiteral("datasource");
    c.order = 1;
    c.panelTypes << QString::fromLatin1(kViewId);
    c.ribbonPage = QStringLiteral("ribbon.page.data");
    return c;
}

nextpilot::plotscope::workbench::IViewContainer sidebarContainer()
{
    nextpilot::plotscope::workbench::IViewContainer c;
    c.id = QString::fromLatin1(kContainerId);
    c.title = QStringLiteral("数据集");
    c.area = QStringLiteral("sidebar");
    c.icon = QStringLiteral("datasource");
    c.order = 1;
    return c;
}

nextpilot::plotscope::workbench::IView datasetTree()
{
    nextpilot::plotscope::workbench::IView v;
    v.id = QString::fromLatin1(kViewId);
    v.name = QStringLiteral("数据集");
    v.container = QString::fromLatin1(kContainerId);
    v.icon = QStringLiteral("datasource");
    v.order = 0;
    return v;
}

nextpilot::plotscope::workbench::IExtensionContributions declaredViews()
{
    nextpilot::plotscope::workbench::IExtensionContributions doc;
    doc.owner = QString::fromLatin1(kOwner);
    doc.viewContainers << activityContainer() << sidebarContainer();
    doc.views << datasetTree();
    return doc;
}

} // namespace

QWidget *createDataSourceTree(workbench::IEditorService *editors, ::nextpilot::plotscope::data::IDataService *service,
                              QWidget *parent)
{
    return new DataSourceTreeWidget(editors, service, parent);
}

DataExplorerContribution::DataExplorerContribution(const ServicesAccessor &accessor)
{
    using namespace nextpilot::plotscope;
    m_declarations = &workbench::viewsRegistry();
    m_providers = accessor.get(workbench::Extensions::ViewProviderService);
    m_commands = accessor.get(workbench::Extensions::CommandService);
    m_editors = accessor.get(workbench::Extensions::EditorService);
    if (!m_providers || !m_editors)
    {
        rollback();
        return;
    }

    const auto doc = declaredViews();
    if (!m_declarations->validate(doc, QString::fromLatin1(kOwner)))
    {
        rollback();
        return;
    }
    m_declarations->declare(doc, QString::fromLatin1(kOwner));

    // 值捕获 m_editors / service：视图 widget 生命周期可能长于本贡献，lambda 不捕获 this。
    // service 经契约解析后传入 widget，widget 不读进程级全局函数。
    auto *editors = m_editors;
    auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
    m_viewRegistration = m_providers->registerProvider(
        QString::fromLatin1(kViewId),
        [editors, service](workbench::Workbench &, commands::ICommandService &, QWidget *parent) {
            return createDataSourceTree(editors, service, parent);
        },
        QString::fromLatin1(kOwner));
    if (!m_viewRegistration)
    {
        rollback();
        return;
    }

    // data.table.open：按 id/table 打开表格，供命令面板/脚本/树双击共用。
    auto regCmd = [this](const char *id, commands::AccessorCommandHandler handler) {
        auto token = commands::commandsRegistry().registerCommand(QString::fromLatin1(id), std::move(handler));
        if (token)
            m_commandTokens.append(std::shared_ptr<base::IDisposable>(std::move(token)));
    };
    regCmd(kCmdOpenTable,
           [editors](const instantiation::ServicesAccessor &accessor, const QVariantMap &args) -> QVariant {
               const int id = args.value(QStringLiteral("id")).toInt();
               const QString table = args.value(QStringLiteral("table")).toString();
               auto *service = ::nextpilot::plotscope::data::serviceFrom(accessor);
               if (!service || !service->datasets().get(id))
                   return QVariant(false);
               const QString useTable = table.isEmpty() ? service->datasets().get(id)->tableNames().value(0) : table;
               return QVariant(openDatasetTable(accessor, id, useTable, editors) >= 0);
           });
    // 数据源操作命令：widget 右键菜单/行内按钮按 id 调用，真实现落在进程级数据中枢。
    regCmd(kCmdRemoveSource, &executeRemoveSource);
    regCmd(kCmdPauseSource, &executePauseSource);
    regCmd(kCmdResumeSource, &executeResumeSource);
    regCmd(kCmdRenameSource, &executeRenameSource);
    regCmd(kCmdSourceInfo, &executeSourceInfo);
    regCmd(kCmdTimeAlign, &executeTimeAlign);
    regCmd(kCmdRemoveAll, &executeRemoveAllSources);
    regCmd(kCmdExportCsv, &executeExportCsv);
    regCmd(kCmdExportSnapshot, &executeExportSnapshot);
    regCmd(kCmdClearCache, &executeClearCache);
    regCmd(kCmdCacheStats, &executeCacheStats);
    regCmd(kCmdReload, &executeReloadSource);
    regCmd(kCmdRecent, &executeRecentFiles);
    regCmd(kCmdDerive, &executeDerive);
    regCmd(kCmdFilter, &executeFilter);
    regCmd(kCmdState, &executeState);
    regCmd(kCmdDeriveList, &executeDeriveList);
    regCmd(kCmdDeriveRemove, &executeDeriveRemove);
    regCmd(kCmdLiveConnect, &executeLiveConnect);
    regCmd(kCmdLiveStats, &executeLiveStats);
    regCmd(kCmdLivePause, &executeLivePause);
    regCmd(kCmdLiveDisconnect, &executeLiveDisconnect);
    regCmd(kCmdRecordStart, &executeRecordStart);
    regCmd(kCmdRecordStop, &executeRecordStop);
    regCmd(kCmdRecordList, &executeRecordList);
    regCmd(kCmdRecordWrite, &executeRecordWrite);
    regCmd(kCmdActivateChannel,
           [editors](const instantiation::ServicesAccessor &accessor, const QVariantMap &args) -> QVariant {
               return executeActivateChannel(accessor, args, editors);
           });
    // 老 DataCommandsHandler 剩余命令面（全量核对补齐）。
    regCmd(kCmdParams, &executeParams);
    regCmd(kCmdSourceList, &executeSourceList);
    regCmd(kCmdConfig, &executeConfig);
    regCmd(kCmdRateSet, &executeRateSet);
    regCmd(kCmdDeriveRefresh, &executeDeriveRefresh);
    regCmd(kCmdTransformSet, &executeTransformSet);
    regCmd(kCmdTransformClear, &executeTransformClear);
    regCmd(kCmdWorkspaceList, &executeWorkspaceList);
    regCmd(kCmdWorkspaceSave, &executeWorkspaceSave);
    regCmd(kCmdWorkspaceRestore, &executeWorkspaceRestore);
    regCmd(kCmdConnect, &executeConnect);
    regCmd(kCmdDisconnect, &executeDisconnect);
    regCmd(kCmdReconnect, &executeReconnect);
    regCmd(kCmdSourceProperties, &executeSourceProperties);
    regCmd(kCmdSeries, &executeSeries);
    regCmd(kCmdExport, &executeExport);
    regCmd(kCmdMarker, &executeMarker);
    m_registered = true;
}

DataExplorerContribution::~DataExplorerContribution() { unregister(); }

void DataExplorerContribution::dispose() { unregister(); }

void DataExplorerContribution::unregister()
{
    if (!m_registered)
        return;
    m_registered = false;
    // IDisposable 析构不触发撤销 lambda：逐个显式 dispose() 再清空（命令注册精确撤销）。
    for (const auto &token : m_commandTokens)
        if (token)
            token->dispose();
    m_commandTokens.clear();
    if (m_viewRegistration)
        m_viewRegistration->dispose();
    m_viewRegistration.reset();
    rollback();
}

void DataExplorerContribution::rollback()
{
    if (m_declarations)
        m_declarations->undeclare(QString::fromLatin1(kOwner));
    if (m_providers)
        m_providers->unregisterOwner(QString::fromLatin1(kOwner));
    m_declarations = nullptr;
    m_providers = nullptr;
}

} // namespace nextpilot::plotscope::contrib::data

namespace {

// 静态自注册 TU：对位 VSCode 模块副作用导入（noexcept + make_unique().release()）。
struct DataExplorerContributionRegistrar
{
    DataExplorerContributionRegistrar() noexcept
    {
        using namespace nextpilot::plotscope;
        workbench::registerWorkbenchContribution2(
            QStringLiteral("core.dataExplorer"),
            [](const instantiation::ServicesAccessor &a) {
                return std::make_unique<contrib::data::DataExplorerContribution>(a).release();
            },
            // 本贡献构造需 EditorService（build() 内才入 serviceCollection），
            // 对位基准 UI/editor 贡献的 BlockRestore（Ready，build 之后）。
            workbench::WorkbenchPhase::BlockRestore);
    }
};
[[maybe_unused]] const DataExplorerContributionRegistrar g_dataExplorerContributionRegistered;

} // namespace
