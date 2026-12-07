#pragma once

#include "StreamInlet.h"

class QTcpServer;
class QTcpSocket;

namespace nextpilot::plotscope::byteio {

// TCP 入口：两种模式，一个契约。
//   - 监听：host 为空 / 0.0.0.0，等对端连入（一对多时只接第一个，后续拒绝并计数）；
//   - 主动连：host 为对端地址，连接建立后开始收字节。
// 收到的字节原样 push 进队列，不拼包、不重传；断链即 closeInlet()。
class TcpInlet final : public StreamInlet
{
public:
    // host 为空或 0.0.0.0 = 监听模式。失败时 valid()=false，error() 给原因。
    TcpInlet(const QString &host, quint16 port, qint64 maxBufferedBytes = 8 * 1024 * 1024);
    ~TcpInlet() override;

    TcpInlet(const TcpInlet &) = delete;
    TcpInlet &operator=(const TcpInlet &) = delete;

    bool valid() const { return m_server != nullptr || m_socket != nullptr; }
    bool listening() const { return m_server != nullptr; }
    bool connected() const;
    QString error() const { return m_error; }

private:
    void attachSocket(QTcpSocket *socket);
    void acceptOne();

    QTcpServer *m_server = nullptr;
    QTcpSocket *m_socket = nullptr;
    QString m_error;
};

} // namespace nextpilot::plotscope::byteio
