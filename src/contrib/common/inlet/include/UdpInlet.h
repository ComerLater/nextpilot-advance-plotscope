#pragma once

#include "StreamInlet.h"

class QUdpSocket;

namespace nextpilot::plotscope::byteio {

// UDP 入口：绑定端点，readyRead 时把每个数据报**原样**推入队列。
//
// 场景：打开一个 mavlink stream（udp://0.0.0.0:14550）→ mavlink 解析器 → dataset；
// 同一路字节可经 outlet 录制为 bin 供回放。inlet 不解析、不拼包、不看内容。
//
// 生命周期：默认持有 socket（自己 bind、自己关），LiveSession 之类的会话层只管
// 绑解析器与统计，不用管 socket 释放。也可以 attach 一个外部 socket（借用模式）。
class UdpInlet final : public StreamInlet
{
public:
    // 绑定监听：host 为空或 0.0.0.0 表示所有网卡。失败时 valid()=false，error() 给原因。
    explicit UdpInlet(const QString &host, quint16 port, qint64 maxBufferedBytes = 8 * 1024 * 1024);
    // 只建壳（origin 用于显示），稍后 attachSocket。
    explicit UdpInlet(const QString &origin);
    ~UdpInlet() override;

    UdpInlet(const UdpInlet &) = delete;
    UdpInlet &operator=(const UdpInlet &) = delete;

    bool valid() const { return m_socket != nullptr; }
    QString error() const { return m_error; }

    // 借用外部 socket（不接管所有权）；takeOwnership=true 时由本类负责关闭释放。
    bool attachSocket(QUdpSocket *socket, bool takeOwnership);
    QUdpSocket *socket() const { return m_socket; }

    // 最近一个数据报的来源（显示"谁在发"，回放/诊断用）。
    QString lastSender() const { return m_lastSender; }

private:
    void connectReadyRead();
    void drainPending();

    QUdpSocket *m_socket = nullptr;
    bool m_ownsSocket = false;
    QString m_error;
    QString m_lastSender;
};

} // namespace nextpilot::plotscope::byteio
