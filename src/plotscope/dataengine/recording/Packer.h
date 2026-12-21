#pragma once

// 打包器执行体：录制格式的成帧器，与解析器 vtable 对偶。
//   解析：字节 → dataset（PsParserVtable::feed）
//   打包：dataset/字节 → 成帧字节 → 输出端（IPacker::writeMessage/writeBytes）
//
// 注册范式与 parserProviders 同构：RecordingFormat 把身份元数据与 IPacker 工厂
// 一次登记，Recorder::create 按 format id 查表取工厂，没有 if/else 分派。
// 新增格式只需提供 IPacker 实现 + 一行注册，不改现有代码。

#include "Sink.h"

#include <QByteArray>
#include <QString>

#include <functional>
#include <memory>

namespace nextpilot::plotscope::rec {

// 成帧器执行体（格式侧）：把写入请求转成成帧字节交给输出端。
// 持有 IByteSink 但不理解投递去向（file/udp 由输出端负责）。
class IPacker
{
public:
    virtual ~IPacker() = default;

    // 打开输出端并写文件头。headerJson 是自包含元信息（mcap 写入 Schema 记录）。
    virtual bool open(std::shared_ptr<IByteSink> sink, const QByteArray &headerJson, QString *err = nullptr) = 0;

    // 写一条带通道与时间戳的消息（mcap 保留 channel/time；raw 忽略）。
    virtual bool writeMessage(const QString &topic, const QByteArray &payload, quint64 timeNs,
                              QString *err = nullptr) = 0;

    // 写原始字节（raw 保真；mcap 走默认通道）。
    virtual bool writeBytes(const QByteArray &data, QString *err = nullptr) = 0;

    // 收尾（不关闭输出端——输出端归调用方）。
    virtual bool close(QString *err = nullptr) = 0;

    virtual bool isOpen() const = 0;
    virtual qint64 bytesWritten() const = 0;
};

// 注册到 RecordingFormat 的执行体工厂：每次 create 产出一个独立实例。
using PackerFactory = std::function<std::shared_ptr<IPacker>()>;

} // namespace nextpilot::plotscope::rec
