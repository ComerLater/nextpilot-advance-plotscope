#include "InletRegistry.h"

namespace nextpilot::plotscope::byteio {

namespace {

// scheme = origin 里第一个 ':' 之前的部分；没有冒号视为无 scheme（返回空串）。
QString schemeOf(const QString &origin)
{
    const int colon = origin.indexOf(QLatin1Char(':'));
    return colon > 0 ? origin.left(colon).toLower() : QString();
}

} // namespace

std::shared_ptr<IInlet> openInlet(const QString &origin, QString *err)
{
    const QString scheme = schemeOf(origin);
    if (scheme.isEmpty())
    {
        if (err)
            *err = QStringLiteral("来源缺少 scheme（应为 file:/path、udp://host:port 这类形式）: %1").arg(origin);
        return nullptr;
    }
    for (const QString &id : InletTable::keys())
    {
        const InletDescriptor *desc = InletTable::find(id);
        if (!desc || !desc->schemes.contains(scheme))
            continue;
        return desc->open(origin, err);
    }
    if (err)
        *err = QStringLiteral("没有注册处理 %1 的入口类型").arg(scheme);
    return nullptr;
}

QString inletIdForExtension(const QString &extension)
{
    const QString ext = extension.startsWith(QLatin1Char('.')) ? extension.mid(1) : extension;
    for (const QString &id : InletTable::keys())
    {
        const InletDescriptor *desc = InletTable::find(id);
        if (desc && desc->extensions.contains(ext, Qt::CaseInsensitive))
            return id;
    }
    return QString();
}

} // namespace nextpilot::plotscope::byteio
