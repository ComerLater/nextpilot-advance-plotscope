
#include "workbench/services/commands/common/commandService.h"

namespace nextpilot::plotscope::commands {
using nextpilot::plotscope::foundation::Result;

// 对位基准 CommandService：服务接口只有 executeCommand。注册/元数据/列表都归
// CommandsRegistry（模块级单例），本门面只把执行入口接到它上面。
Result<QVariant> CommandService::executeCommand(const QString &id, const QVariantMap &args)
{
    if (id.isEmpty())
        return nextpilot::plotscope::foundation::fail(QStringLiteral("E_NO_COMMAND"), QStringLiteral("空命令 id"));
    Result<QVariant> out{QVariant()};
    QString error;
    if (!m_registry.executeById(id, args, &out, &error))
    {
        if (out.error().code.isEmpty())
            return nextpilot::plotscope::foundation::fail(QStringLiteral("E_NO_COMMAND"), error);
        return out;
    }
    return out;
}

} // namespace nextpilot::plotscope::commands
