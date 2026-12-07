#pragma once

#include "StreamInlet.h"

// 串口入口：QSerialPort 的 readyRead → push。
//
// 编译条件：Qt 装 SerialPort 模块时才编（PS_HAVE_SERIALPORT）。模块缺失时不提供该类，
// 注册表里也就没有 "serial" opener——调用方拿到的是"没有注册处理 serial 的入口类型"，
// 而不是一个假实现。StreamInlet 已经把 live 语义落好，串口只是上游不同。
#if defined(PS_HAVE_SERIALPORT)

class QSerialPort;

namespace nextpilot::plotscope::byteio {

class SerialInlet final : public StreamInlet
{
public:
    // 波特率用整数（bps）。dataBits/parity/stopBits 走默认 8N1，够覆盖飞控串口。
    SerialInlet(const QString &device, int baudRate, qint64 maxBufferedBytes = 8 * 1024 * 1024);
    ~SerialInlet() override;

    SerialInlet(const SerialInlet &) = delete;
    SerialInlet &operator=(const SerialInlet &) = delete;

    bool valid() const { return m_port != nullptr; }
    QString error() const { return m_error; }

private:
    QSerialPort *m_port = nullptr;
    QString m_error;
};

} // namespace nextpilot::plotscope::byteio

#endif // PS_HAVE_SERIALPORT
