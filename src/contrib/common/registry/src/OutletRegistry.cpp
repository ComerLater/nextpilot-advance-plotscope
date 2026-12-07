#include "OutletRegistry.h"

namespace nextpilot::plotscope::byteio {

namespace {

QString schemeOf(const QString &target)
{
    const int colon = target.indexOf(QLatin1Char(':'));
    return colon > 0 ? target.left(colon).toLower() : QString();
}

} // namespace

std::shared_ptr<IOutlet> openOutlet(const QString &target, bool append, QString *err)
{
    const QString scheme = schemeOf(target);
    if (scheme.isEmpty())
    {
        if (err)
            *err = QStringLiteral("目标缺少 scheme（应为 file:/path、udp://host:port 这类形式）: %1").arg(target);
        return nullptr;
    }
    for (const QString &id : OutletTable::keys())
    {
        const OutletDescriptor *desc = OutletTable::find(id);
        if (!desc || !desc->schemes.contains(scheme))
            continue;
        return desc->open(target, append, err);
    }
    if (err)
        *err = QStringLiteral("没有注册处理 %1 的出口类型").arg(scheme);
    return nullptr;
}

bool outletRegistered(const QString &id) { return OutletTable::find(id) != nullptr; }

} // namespace nextpilot::plotscope::byteio
