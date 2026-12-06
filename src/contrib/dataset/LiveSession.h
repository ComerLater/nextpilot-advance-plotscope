#pragma once

// 实时字节源会话（UDP 优先，架构预留 TCP/串口）。
//
// 为什么在这一层：需求原文「一个数据源只有一个字节来源，但可以有多个解析器」。
// ingest() 的 openSource 是**同步读完**语义，不适合持续流。本类复用同一条
// SourceRegistry + IngestPipeline 编排，但把"读字节"换成 QUdpSocket 的
// readyRead 推送：数据报到达 → pipeline.feed(sourceId, ...) → 解析器扇出落库。
//
// 内存铁律：不攒全量字节，每个数据报读完即弃；常驻内存 = 单个数据报缓冲。
// 1:1 对齐老 LiveConnectDialog + data.live.stats 的语义，但走 VSCode 命令面。

#include "DataSource.h"
#include "IByteSource.h"
#include "IngestPipeline.h"
#include "SourceRegistry.h"

#include <QHash>
#include <QHostAddress>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>

class QUdpSocket;

namespace nextpilot::plotscope::data {
class DataService;
}

namespace nextpilot::plotscope::dataset {

// UdpByteSource：把 QUdpSocket 适配成 IByteSource（非阻塞语义）。
// read() 拷贝一个待处理数据报；atEnd() 恒 false（流无末尾）；totalBytes()=0。
// 注意：这是"拉取"视图；LiveSession 实际走 readyRead 推送，本类主要用于
// 让实时源与文件源共用 ingest 的类型契约与诊断工具。
class UdpByteSource final : public parser::IByteSource
{
public:
    explicit UdpByteSource(QUdpSocket *socket, QString origin);
    ~UdpByteSource() override;

    qint64 read(char *buf, qint64 maxBytes) override;
    bool atEnd() const override { return false; }
    qint64 totalBytes() const override { return m_total; }
    QString origin() const override { return m_origin; }

private:
    QUdpSocket *m_socket = nullptr;
    QString m_origin;
    qint64 m_total = 0;
};

// 单个实时会话：一个 UDP 端点 + 绑定的解析器 + 产出的数据集。
struct LiveSessionInfo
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

// 会话管理器：进程级持有所有实时会话，DataService 生命周期内有效。
// 通过命令面（data.live.connect / data.live.stats / data.live.pause 等）消费。
class LiveSessionManager final : public QObject
{
    Q_OBJECT
public:
    explicit LiveSessionManager(data::DataService *service, QObject *parent = nullptr);
    ~LiveSessionManager() override;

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
    // 断开并移除会话（数据源与数据集按 removeSource 语义清理）。
    bool disconnect(int sourceId);

    // data.live.stats：会话快照（老面板 updateLiveStatus 的数据源）。
    QVariantList stats() const;

    // 按 sourceId 取会话（只读）。
    const LiveSessionInfo *session(int sourceId) const;

private:
    struct Session;
    data::DataService *m_service = nullptr;
    // QHash 值需可拷贝（隐式共享 detach），故存裸指针；所有权归本管理器，析构时清理。
    QHash<int, Session *> m_sessions;
};

} // namespace nextpilot::plotscope::dataset
