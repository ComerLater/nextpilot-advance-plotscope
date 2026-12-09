#pragma once

#include "contrib/common/result.h"
#include "Dataset.h"
#include "IByteSource.h"
#include "base/common/errors.h"

#include <QByteArray>
#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

namespace nextpilot::plotscope::dataset {
class DatasetRegistry;
class SourceRegistry;
} // namespace nextpilot::plotscope::dataset

namespace nextpilot::plotscope::rec {
class Recorders; // 前向声明：录制旁路（dataload 只是引用，所有权归 ps_recording）
}

namespace nextpilot::plotscope::context {

class IngestPipeline;

using nextpilot::plotscope::dataset::DatasetId;
using nextpilot::plotscope::dataset::DatasetRegistry;
using nextpilot::plotscope::dataset::kInvalidDataset;
using nextpilot::plotscope::dataset::SourceRegistry;
using nextpilot::plotscope::foundation::Result;
using nextpilot::plotscope::parser::IByteSource;

// 摄取编排器：**读字节 -> 扇出给解析器 -> 落库**。
//
// 架构定位（ARCHITECTURE.md §3.3 / AGENTS.md §3 P0-1）：
//   需求原文：
//     「数据解析，一般只能选择一个前端（文件或流），但是可以选择多种解析器
//       （因为源，比如 udp 中可能包含多种格式数据），也就是将这份数据同时喂给
//       多个 parse，出的结果落库 dataset。」
//
// 于是"读字节"这件事必须**只做一次**，且由宿主统一编排：
//
//   ┌── IngestOrchestrator ────────────────────────────────────┐
//   │ 1) 打开字节来源（文件 / 未来：UDP、串口）                 │
//   │ 2) 建 DataSource（运行时实例：来源 + 解析绑定 + 数据集）  │
//   │ 3) 按绑定逐个创建解析器实例（扇出）                        │
//   │ 4) 循环：read 一块 -> feed 给所有活跃通道                 │
//   │ 5) finish：冲刷残留（文件尾半帧、索引表、参数段）          │
//   │ 6) 收尾：刷新 schema 投影，返回数据集 id                   │
//   └──────────────────────────────────────────────────────────┘
//
// 与旧通路的区别：
//   过去每个格式驱动自己 QFile 自己读自己写 Dataset，于是
//   每加一个格式要写一份读文件的代码，且录制旁路覆盖不到它们。
//   现在格式知识归解析器（SPI），编排归宿主，两者都不重复。
//
// **宿主策略也在这一层**（不属于解析器）：
//   - 表名映射：解析器只认字节，给不出"这张表叫什么"；
//   - 缓存：按内容指纹复用已解析的数据集（ps-cache，与身份同一把指纹）；
//   - 稳定 id：录制/回放时数据集 id 不能漂移。
//
// 内存纪律：常驻内存 = 一个读取缓冲 + 每个解析器一批，与文件大小无关。
// 一次摄取的**宿主策略**（不属于解析器，也不属于格式）。
//
// 这三项都是"读字节 → 落库"这条路上、解析器不该管的事：
//   · 表名：解析器只认字节，给不出"这张表叫什么"；
//   · 缓存：按内容指纹复用已解析的数据集（与 dataset 身份同一指纹）；
//   · 稳定 id：录制/回放时数据集 id 不能随会话漂移。
struct IngestOptions
{
    // 表名改写：把解析器产出的表改名为此（空 = 沿用解析器给出的表名）。
    // 只在**单表格式**上声明（见 IMessageParser::preferredTableName）。
    QString tableName;

    // 缓存：复用按内容指纹（采样 SHA256）存下的已解析数据集。
    // 与 dataset 身份共用同一指纹；只对**文件**来源有意义（流没有稳定内容）。
    // 指纹为空时不走缓存（宁可重新解析，不用 size+mtime 兜底）。
    bool useCache = false;

    // 内容去重：相同字节内容 + 同解析器跨文件名复用同一 DatasetId（身份与句柄分离）。
    // 默认开启；data.reload 这类"强制重新解析"的路径须置 false 绕过去重，
    // 否则会复用旧数据集、随后旧源移除把它删掉（悬空）。
    bool bypassContentDedup = false;

    // 稳定 id：录制/回放时用它入仓，避免会话内自增 id 漂移。
    // kInvalidDataset = 自动分配。
    DatasetId stableId = kInvalidDataset;

    // 解析参数（JSON 字符串）：由导入对话框收集、经 data.load 透传。
    // 宿主不解释内容，只透传给每个解析器实例的 configure(ctx, json)。
    // 空 = 解析器用内置默认（老调用不变）。
    QByteArray parserOptions;
};

// 解析缓存的进程内计数（供 data.cache.stats 展示"命中率"）。
// 只统计"这次打开是否复用了 .psc"，不统计写缓存成功与否。
struct ParseCacheCounters
{
    qint64 hits = 0;   // 复用缓存、跳过解析
    qint64 misses = 0; // 走真解析（含"有缓存但指纹失效"）
    qint64 writes = 0; // 解析完写出缓存
};
ParseCacheCounters &parseCacheCounters();
void resetParseCacheCounters();

// 源连接信息：一条**激活态**数据源（UDP/TCP/串口）的运行快照。
// live 与 file 没有本质区别——都是"源 + 解析绑定 + 数据集"，差别只在字节驱动
// （同步读 vs readyRead 推送），都由本编排器统一承载，不再有独立的 Live 概念。
struct SourceConnectionInfo
{
    int sourceId = -1;
    QString name;
    QString endpoint;
    QStringList parsers;
    bool paused = false;
    qint64 packets = 0;
    qint64 bytes = 0;
    qint64 dropped = 0;
    QString error;
};

class IngestOrchestrator final : public QObject
{
    Q_OBJECT
public:
    using Options = IngestOptions;

    // recorders：录制旁路（字节扇出到录制路），可空（独立测试/headless 无录制）。
    // 所有权归 ps_recording（DI 单例），本编排器只引用。
    IngestOrchestrator(DatasetRegistry &repo, SourceRegistry &sources, IngestPipeline &pipeline,
                       rec::Recorders *recorders = nullptr, QObject *parent = nullptr);
    ~IngestOrchestrator() override;

    // 打开一个文件源，按 parserIds 绑定解析器，读完全部字节。
    //
    // parserIds 为空时，按 path 的后缀自动选择一个解析器
    // （后缀匹配 -> 内容嗅探），这正是"打开一个 .ulg 就自动解析"的路径。
    //
    // 返回主数据集 id（第一个解析器产出）。失败时 err 说明原因。
    Result<int> openFile(const QString &path, const QStringList &parserIds = QStringList(),
                         const QString &topicFilter = QString(), const Options &options = Options());

    // 从任意字节来源载入（文件 / 流 / 内存片段共用同一编排）。
    // source 由调用方持有，其生命周期须覆盖本调用。
    Result<int> openSource(IByteSource &source, const QStringList &parserIds, const QString &topicFilter = QString(),
                           const QString &origin = QString(), const Options &options = Options());

    // 上一次 open 产出的**全部**数据集 id（扇出的各路）。
    const QVector<int> &datasetIds() const { return m_datasetIds; }

    // 上一次 open 使用的源 id。
    int sourceId() const { return m_sourceId; }

    // ---- 激活态源（流式字节驱动）：与 openFile/openSource 同一条 sources+pipeline 编排 ----

    // 连接一个 UDP 端点。parserIds 为空时按 formatHint 嗅探/选默认解析器。
    // 返回 sourceId（>=0 成功），失败返回 -1 并填 err。
    int connectUdp(const QString &host, quint16 port, const QStringList &parserIds, const QString &formatHint,
                   QString *err);

    // 连接 TCP 端点。host 为空或 0.0.0.0 = 监听模式（等对方连入）；否则主动连。
    // 与 UDP 同一出口：字节进 pipeline 扇出。templatePath 读成 parser options JSON。
    int connectTcp(const QString &host, quint16 port, const QStringList &parserIds, const QString &templatePath,
                   QString *err, QString *modeOut = nullptr);

    // 连接串口（Linux/Unix termios + QSocketNotifier）。baud 为整数波特率。
    // 非 Unix 平台返回 -1 并填"不支持"。
    int connectSerial(const QString &device, int baud, const QStringList &parserIds, const QString &templatePath,
                      QString *err);

    // 暂停/恢复接收（底层 socket 不关闭，只停 feed）。
    bool pause(int sourceId, bool paused);
    // 断开并移除连接（数据源与数据集按 removeSource 语义清理）。
    bool disconnect(int sourceId);

    // data.live.stats：连接快照。
    QVariantList stats() const;

    // 按 sourceId 取连接（只读）。
    const SourceConnectionInfo *connection(int sourceId) const;

private:
    // 打开 + 绑定 + 读取 + 收尾的共同实现。
    Result<int> ingest(IByteSource &source, const QStringList &parserIds, const QString &topicFilter,
                       const QString &origin, const Options &options);

    DatasetRegistry &m_repo;
    SourceRegistry &m_sources;
    IngestPipeline &m_pipeline;
    rec::Recorders *m_recorders = nullptr; // 录制旁路：字节扇出，可空
    int m_sourceId = -1;
    QVector<int> m_datasetIds;

    // 激活态连接：QHash 值需可拷贝（隐式共享 detach），故存裸指针；
    // 所有权归本编排器，disconnect/析构时清理。
    struct Connection;
    QHash<int, Connection *> m_connections;
};

} // namespace nextpilot::plotscope::context
