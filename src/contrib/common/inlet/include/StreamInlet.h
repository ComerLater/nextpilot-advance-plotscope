#pragma once

#include "Inlet.h"

namespace nextpilot::plotscope::byteio {

// 流入口基类：**push/pull 适配器**。
//
// 文件是"拉"（read 主动读），实时源是"推"（readyRead / 端口回调把字节送到门口），
// 而解析链只会"拉"。本类就是那道转换：上游 push 字节进队列，下游 read 出队。
//
// 常驻内存铁律：队列有上限（默认 8 MiB），超限**丢最旧**并计入 droppedBytes()——
// 宁可丢帧也不胀内存，与老 LiveSession 的"常驻 = 单个数据报"口径一致。
//
// 暂停：paused() 期间 push 的字节直接丢弃并计数，socket 不关（恢复后接着收）。
class StreamInlet : public IInlet
{
public:
    explicit StreamInlet(QString origin = QString(), qint64 maxBufferedBytes = 8 * 1024 * 1024);
    ~StreamInlet() override = default;

    // 上游送入字节（UDP 数据报、TCP 分片、串口块）。线程内调用，非线程安全。
    void push(const QByteArray &data);
    void push(const char *data, qint64 size);

    qint64 read(char *buf, qint64 maxBytes) override;
    // 上游关闭且缓冲读空才算末尾；流在持续收数据时恒 false。
    bool atEnd() const override { return m_closed && m_pending == 0; }
    qint64 totalBytes() const override { return m_total; }
    QString origin() const override { return m_origin; }

    // 上游结束（socket 断开 / 停止采集）：已入队字节仍可读完。
    void closeInlet();
    bool closed() const { return m_closed; }

    void setPaused(bool paused) { m_paused = paused; }
    bool paused() const { return m_paused; }

    // 诊断：当前待读字节、累计入队、因上限/暂停丢弃的字节。
    qint64 pendingBytes() const { return m_pending; }
    qint64 droppedBytes() const { return m_dropped; }

protected:
    void setOrigin(const QString &origin) { m_origin = origin; }

private:
    // 丢弃最旧的 n 字节（保留未读部分）。
    void dropOldest(qint64 bytes);

    QString m_origin;
    QByteArray m_buffer;
    qint64 m_readPos = 0; // m_buffer 内已消费偏移
    qint64 m_pending = 0;
    qint64 m_total = 0;
    qint64 m_dropped = 0;
    qint64 m_maxBuffered = 8 * 1024 * 1024;
    bool m_closed = false;
    bool m_paused = false;
};

} // namespace nextpilot::plotscope::byteio
