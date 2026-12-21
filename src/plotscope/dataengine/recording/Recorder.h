#pragma once

#include "Packer.h"
#include "RecordingFormat.h"
#include "base/common/result.h"
#include "Sink.h"

#include <QByteArray>
#include <QString>

#include <memory>

namespace nextpilot::plotscope::rec {
using nextpilot::plotscope::contrib::Error;
using nextpilot::plotscope::contrib::fail;
using nextpilot::plotscope::contrib::Result;

// 一路录制：**格式 × 后端**的组合体。
//
// 这是需求「数据录制，可以同时录制多种格式（raw，mcap）、多种后端（文件,udp）」
// 的直接落点：多路录制 = 多个 Recorder 实例，各自带自己的格式与后端。
//
// 组合关系：
//
//   Recorder
//     ├── 成帧器（格式侧）：IPacker 实现，经格式注册的工厂创建 —— 决定字节长什么样
//     └── 输出端（后端侧）：FileSink / UdpSink                  —— 决定字节送到哪
//
// 格式走注册表（身份 + packer 工厂），后端为宿主固定集；
// 组合时按 format id 查表取工厂——新增格式不需要改本类。
class Recorder
{
public:
    Recorder() = default;
    ~Recorder();

    // 按 (格式, 后端) 组合创建。
    // 未知格式或后端返回 false，并在 err 里说明缺哪一个。
    static nextpilot::plotscope::contrib::Result<std::shared_ptr<Recorder>>
    create(const QString &formatId, const QString &backendId, const QString &endpoint,
           const QByteArray &headerJson = QByteArray(), QString *err = nullptr);

    // 写入一条消息（带通道名与时间戳）。
    // raw 格式忽略通道与时间（它只保真字节流）；mcap 保留。
    bool writeMessage(const QString &topic, const QByteArray &payload, quint64 timeNs, QString *err = nullptr);

    // 写入原始字节（仅 raw 格式有意义）。
    bool writeBytes(const QByteArray &data, QString *err = nullptr);

    // 收尾（冲刷 + 写尾记录）。
    bool close(QString *err = nullptr);

    bool isOpen() const;
    // 实际落盘/投递字节数 = 成帧器累计值（含魔数与头），mcap/raw 各计各的。
    qint64 bytesWritten() const;
    QString formatId() const { return m_formatId; }
    QString backendId() const { return m_backendId; }

private:
    QString m_formatId;
    QString m_backendId;
    std::shared_ptr<IByteSink> m_sink;
    std::shared_ptr<IPacker> m_packer;
};

} // namespace nextpilot::plotscope::rec
