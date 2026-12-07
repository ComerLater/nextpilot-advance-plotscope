#include "TcpInlet.h"

#include <QHostAddress>
#include <QTcpServer>
#include <QTcpSocket>

namespace nextpilot::plotscope::byteio {

namespace {

QString originOf(const QString &host, quint16 port)
{
    const QString h = host.isEmpty() ? QStringLiteral("0.0.0.0") : host;
    return QStringLiteral("tcp://%1:%2").arg(h).arg(port);
}

} // namespace

TcpInlet::TcpInlet(const QString &host, quint16 port, qint64 maxBufferedBytes)
    : StreamInlet(originOf(host, port), maxBufferedBytes)
{
    const bool anyHost = host.isEmpty() || host == QLatin1String("0.0.0.0") || host == QLatin1String("*");
    if (anyHost)
    {
        m_server = new QTcpServer();
        QHostAddress address(QHostAddress::AnyIPv4);
        if (!m_server->listen(address, port))
        {
            m_error = QStringLiteral("TCP 监听失败 :%1：%2").arg(port).arg(m_server->errorString());
            delete m_server;
            m_server = nullptr;
            return;
        }
        setOrigin(originOf(QStringLiteral("0.0.0.0"), m_server->serverPort()));
        QObject::connect(m_server, &QTcpServer::newConnection, m_server, [this]() { acceptOne(); });
        return;
    }

    m_socket = new QTcpSocket();
    attachSocket(m_socket);
    // 主动连：连接建立后开始收字节；失败只记错误，valid() 仍为 true（socket 存在）。
    QObject::connect(m_socket, &QTcpSocket::connected, m_socket, [this]() { m_error.clear(); });
    QObject::connect(m_socket, &QTcpSocket::errorOccurred, m_socket, [this](QAbstractSocket::SocketError) {
        m_error = m_socket ? m_socket->errorString() : QString();
    });
    m_socket->connectToHost(host, port);
}

TcpInlet::~TcpInlet()
{
    closeInlet();
    // socket 由本类创建（监听模式下 accept 出来的也归本类），析构时统一回收。
    delete m_socket;
    delete m_server;
    m_socket = nullptr;
    m_server = nullptr;
}

bool TcpInlet::connected() const { return m_socket && m_socket->state() == QAbstractSocket::ConnectedState; }

void TcpInlet::attachSocket(QTcpSocket *socket)
{
    QObject::connect(socket, &QTcpSocket::readyRead, socket, [this, socket]() {
        while (socket->bytesAvailable() > 0)
            push(socket->readAll());
    });
    QObject::connect(socket, &QTcpSocket::disconnected, socket, [this]() { closeInlet(); });
}

void TcpInlet::acceptOne()
{
    while (m_server && m_server->hasPendingConnections())
    {
        QTcpSocket *candidate = m_server->nextPendingConnection();
        if (!candidate)
            continue;
        // 一个数据源一个入口：只接第一个，其余连接直接断开（由会话层决定是否另开数据源）。
        if (m_socket)
        {
            candidate->disconnectFromHost();
            candidate->deleteLater();
            continue;
        }
        m_socket = candidate;
        attachSocket(m_socket);
    }
}

} // namespace nextpilot::plotscope::byteio
