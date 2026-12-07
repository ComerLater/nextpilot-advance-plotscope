#include "ByteIoRegistrations.h"

#include "FileInlet.h"
#include "FileOutlet.h"
#include "InletRegistry.h"
#include "OutletRegistry.h"
#include "TcpInlet.h"
#include "UdpInlet.h"
#if defined(PS_HAVE_SERIALPORT)
#include "SerialInlet.h"
#endif

#include <memory>

namespace nextpilot::plotscope::byteio {

namespace {

// "file:/path" / "file:///path" / "file://path" → "/path"；没有 scheme 原样返回。
QString stripScheme(const QString &origin, const QString &scheme)
{
    const QString prefix = scheme + QLatin1Char(':');
    if (!origin.startsWith(prefix, Qt::CaseInsensitive))
        return origin;
    QString rest = origin.mid(prefix.size());
    while (rest.startsWith(QLatin1String("//")))
        rest.remove(0, 2);
    return rest;
}

// "udp://host:port" → (host, port)。缺端口/端口非法则失败。
bool parseEndpoint(const QString &origin, const QString &scheme, QString *host, quint16 *port)
{
    const QString rest = stripScheme(origin, scheme);
    const int colon = rest.lastIndexOf(QLatin1Char(':'));
    if (colon <= 0)
        return false;
    bool ok = false;
    const uint value = rest.mid(colon + 1).toUInt(&ok);
    if (!ok || value == 0 || value > 65535)
        return false;
    *host = rest.left(colon);
    *port = static_cast<quint16>(value);
    return true;
}

} // namespace

void registerBuiltinInlets()
{
    InletTable::insert(QStringLiteral("file"),
                       InletDescriptor{QStringLiteral("file"),
                                       {QStringLiteral("file")},
                                       {},
                                       [](const QString &origin, QString *err) -> std::shared_ptr<IInlet> {
                                           const QString path = stripScheme(origin, QStringLiteral("file"));
                                           auto inlet = std::make_shared<FileInlet>(path);
                                           if (!inlet->valid())
                                           {
                                               if (err)
                                                   *err = inlet->error();
                                               return nullptr;
                                           }
                                           return inlet;
                                       }});

    InletTable::insert(QStringLiteral("udp"),
                       InletDescriptor{QStringLiteral("udp"),
                                       {QStringLiteral("udp")},
                                       {},
                                       [](const QString &origin, QString *err) -> std::shared_ptr<IInlet> {
                                           QString host;
                                           quint16 port = 0;
                                           if (!parseEndpoint(origin, QStringLiteral("udp"), &host, &port))
                                           {
                                               if (err)
                                                   *err =
                                                       QStringLiteral("UDP 端点应为 udp://host:port: %1").arg(origin);
                                               return nullptr;
                                           }
                                           auto inlet = std::make_shared<UdpInlet>(host, port);
                                           if (!inlet->valid())
                                           {
                                               if (err)
                                                   *err = inlet->error();
                                               return nullptr;
                                           }
                                           return inlet;
                                       }});

    InletTable::insert(QStringLiteral("tcp"),
                       InletDescriptor{QStringLiteral("tcp"),
                                       {QStringLiteral("tcp")},
                                       {},
                                       [](const QString &origin, QString *err) -> std::shared_ptr<IInlet> {
                                           QString host;
                                           quint16 port = 0;
                                           if (!parseEndpoint(origin, QStringLiteral("tcp"), &host, &port))
                                           {
                                               if (err)
                                                   *err =
                                                       QStringLiteral("TCP 端点应为 tcp://host:port: %1").arg(origin);
                                               return nullptr;
                                           }
                                           auto inlet = std::make_shared<TcpInlet>(host, port);
                                           if (!inlet->valid())
                                           {
                                               if (err)
                                                   *err = inlet->error();
                                               return nullptr;
                                           }
                                           return inlet;
                                       }});

#if defined(PS_HAVE_SERIALPORT)
    InletTable::insert(
        QStringLiteral("serial"),
        InletDescriptor{QStringLiteral("serial"),
                        {QStringLiteral("serial")},
                        {},
                        [](const QString &origin, QString *err) -> std::shared_ptr<IInlet> {
                            // "serial://COM3@115200"
                            const QString rest = stripScheme(origin, QStringLiteral("serial"));
                            const int at = rest.lastIndexOf(QLatin1Char('@'));
                            const QString device = at > 0 ? rest.left(at) : rest;
                            bool ok = true;
                            int baud = 115200;
                            if (at > 0)
                                baud = rest.mid(at + 1).toInt(&ok);
                            if (device.isEmpty() || !ok || baud <= 0)
                            {
                                if (err)
                                    *err = QStringLiteral("串口端点应为 serial://COM3@115200: %1").arg(origin);
                                return nullptr;
                            }
                            auto inlet = std::make_shared<SerialInlet>(device, baud);
                            if (!inlet->valid())
                            {
                                if (err)
                                    *err = inlet->error();
                                return nullptr;
                            }
                            return inlet;
                        }});
#endif
}

void registerBuiltinOutlets()
{
    OutletTable::insert(
        QStringLiteral("file"),
        OutletDescriptor{QStringLiteral("file"),
                         {QStringLiteral("file")},
                         [](const QString &target, bool append, QString *err) -> std::shared_ptr<IOutlet> {
                             const QString path = stripScheme(target, QStringLiteral("file"));
                             auto outlet = std::make_shared<FileOutlet>(path, append);
                             if (!outlet->valid())
                             {
                                 if (err)
                                     *err = outlet->error();
                                 return nullptr;
                             }
                             return outlet;
                         }});
}

} // namespace nextpilot::plotscope::byteio
