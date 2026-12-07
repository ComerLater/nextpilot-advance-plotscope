#pragma once

#include <QByteArray>
#include <QString>

namespace nextpilot::plotscope::byteio {

// 字节入口（Inlet）：**吐出原始字节的对象**——文件、UDP、TCP、串口都实现它。
// 字节可能是二进制（.ulg、.blf、rosbag2）也可能是文本（.csv、.txt、.json），
// 入口**不判类型、不解码**，原样交给 parse 解析成 dataset：
//
//   inlet ──原始字节──> parse ──> dataset ──pack──> outlet
//
// 为什么叫 inlet 而不是 source：source 在仓库里同时被"源码"、"数据源(DataSource)"、
// "数据集来源"用过，指代不清。inlet 只指一件事：原始字节从哪进来。出口对应 outlet。
//
// 架构定位（ARCHITECTURE.md §3.3）：
//   需求原文：「数据解析，一般只能选择一个前端（文件或流）」。一个数据源有且只有一个
//   入口，解析器是它的**下游**。
//
// 家族（一类一个文件，本头只有契约）：
//   FileInlet.hpp   文件：拉取语义，读到文件末尾 atEnd()=true
//   StreamInlet.hpp 流基类：push/pull 适配器，上游把字节推入队列，read() 出队
//   UdpInlet.hpp    UDP：绑定端点，readyRead → push
//   TcpInlet.hpp    TCP：监听或主动连，收到字节 → push
//   SerialInlet.hpp 串口：QSerialPort readyRead → push（模块可用时编）
//
// 约束：
//   - 常驻内存与总量无关：文件只驻留一个读缓冲，流只驻留队列上限，超出即丢并计数；
//   - 只依赖 Qt6::Core（UDP/TCP 另需 Qt6::Network，串口另需 Qt6::SerialPort）；
//   - 具体入口类型由模块通过 InletRegistry 注册 opener，本头与实现都不认识业务。
class IInlet
{
public:
    virtual ~IInlet() = default;

    // 读一批字节到 buf。返回实际读取的字节数；0 表示暂时没有数据
    // （流）或已到末尾（文件）。出错返回负数。
    virtual qint64 read(char *buf, qint64 maxBytes) = 0;

    // 是否已到末尾（文件读到尾 / 流被上游关闭且缓冲读空）。流在收到数据前为 false。
    virtual bool atEnd() const = 0;

    // 总字节数：文件为文件大小；流为累计进入量。不确定返回 0。
    virtual qint64 totalBytes() const = 0;

    // 入口标识（路径 / 端点），用于显示与错误信息。
    virtual QString origin() const = 0;

    // 便捷接口：按缓冲大小分批读。缓冲是**唯一**的常驻内存，与总量无关。
    qint64 readChunk(QByteArray &buffer, qint64 maxBytes = 256 * 1024)
    {
        buffer.resize(static_cast<int>(maxBytes));
        const qint64 n = read(buffer.data(), maxBytes);
        if (n < 0)
            return n;
        buffer.resize(static_cast<int>(n));
        return n;
    }
};

} // namespace nextpilot::plotscope::byteio
