#include "SerialInlet.h"

#if defined(PS_HAVE_SERIALPORT)

#include <QSerialPort>

namespace nextpilot::plotscope::byteio {

SerialInlet::SerialInlet(const QString &device, int baudRate, qint64 maxBufferedBytes)
    : StreamInlet(QStringLiteral("serial://%1@%2").arg(device).arg(baudRate), maxBufferedBytes)
{
    m_port = new QSerialPort();
    m_port->setPortName(device);
    m_port->setBaudRate(baudRate);
    m_port->setDataBits(QSerialPort::Data8);
    m_port->setParity(QSerialPort::NoParity);
    m_port->setStopBits(QSerialPort::OneStop);
    m_port->setFlowControl(QSerialPort::NoFlowControl);
    if (!m_port->open(QIODevice::ReadOnly))
    {
        m_error = QStringLiteral("串口打开失败 %1：%2").arg(device, m_port->errorString());
        delete m_port;
        m_port = nullptr;
        return;
    }
    QObject::connect(m_port, &QSerialPort::readyRead, m_port, [this]() {
        if (m_port)
            push(m_port->readAll());
    });
    QObject::connect(m_port, &QSerialPort::errorOccurred, m_port, [this](QSerialPort::SerialPortError error) {
        // 设备拔出/读错误：上游结束，但已入队字节仍可读完。
        if (error != QSerialPort::NoError)
            closeInlet();
    });
}

SerialInlet::~SerialInlet()
{
    closeInlet();
    if (m_port)
        m_port->close();
    delete m_port;
    m_port = nullptr;
}

} // namespace nextpilot::plotscope::byteio

#endif // PS_HAVE_SERIALPORT
