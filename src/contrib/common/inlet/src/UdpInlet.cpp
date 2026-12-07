#include "UdpInlet.h"

#include <QHostAddress>
#include <QUdpSocket>

namespace nextpilot::plotscope::byteio {

namespace {

QString originOf(const QString &host, quint16 port)
{
    const QString h = host.isEmpty() ? QStringLiteral("0.0.0.0") : host;
    return QStringLiteral("udp://%1:%2").arg(h).arg(port);
}

} // namespace

UdpInlet::UdpInlet(const QString &host, quint16 port, qint64 maxBufferedBytes)
    : StreamInlet(originOf(host, port), maxBufferedBytes)
{
    auto *socket = new QUdpSocket();
    QHostAddress address;
    const bool anyHost = host.isEmpty() || host == QLatin1String("0.0.0.0") || host == QLatin1String("*");
    if (anyHost)
        address = QHostAddress(QHostAddress::AnyIPv4);
    else if (!address.setAddress(host))
    {
        m_error = QStringLiteral("非法地址: %1").arg(host);
        delete socket;
        return;
    }
    // ShareAddress：同一端口可被诊断工具/多实例共用，仍是同一个 UDP 端点语义。
    if (!socket->bind(address, port, QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint))
    {
        m_error = QStringLiteral("UDP 绑定失败 %1:%2：%3").arg(address.toString()).arg(port).arg(socket->errorString());
        delete socket;
        return;
    }
    m_socket = socket;
    m_ownsSocket = true;
    // 端口 0 时回填真实端口，origin 与实际一致。
    setOrigin(originOf(address.toString(), socket->localPort()));
    connectReadyRead();
}

UdpInlet::UdpInlet(const QString &origin) : StreamInlet(origin) {}

UdpInlet::~UdpInlet()
{
    closeInlet();
    if (m_ownsSocket)
        delete m_socket;
    m_socket = nullptr;
}

bool UdpInlet::attachSocket(QUdpSocket *socket, bool takeOwnership)
{
    if (!socket)
        return false;
    if (m_ownsSocket)
        delete m_socket;
    m_socket = socket;
    m_ownsSocket = takeOwnership;
    m_error.clear();
    connectReadyRead();
    return true;
}

void UdpInlet::connectReadyRead()
{
    // 以 socket 自身为 context：socket 先死则连接自动断开，不会回调到已析构的 inlet。
    QObject::connect(m_socket, &QUdpSocket::readyRead, m_socket, [this]() { drainPending(); });
}

void UdpInlet::drainPending()
{
    while (m_socket && m_socket->hasPendingDatagrams())
    {
        const qint64 size = m_socket->pendingDatagramSize();
        if (size <= 0)
            continue;
        QByteArray datagram;
        datagram.resize(static_cast<int>(size));
        QHostAddress sender;
        quint16 senderPort = 0;
        const qint64 n = m_socket->readDatagram(datagram.data(), size, &sender, &senderPort);
        if (n < 0)
            break;
        datagram.resize(static_cast<int>(n));
        m_lastSender = QStringLiteral("%1:%2").arg(sender.toString()).arg(senderPort);
        // 一个数据报=一次 push，不跨包拼接：解析器按自己的帧界定处理。
        push(datagram);
    }
}

} // namespace nextpilot::plotscope::byteio
