
#include "workbench/services/commands/common/commandService.h"

#include "base/common/errors.h"

namespace nextpilot::plotscope::commands {

// 对位基准 CommandService.executeCommand（commandService.ts:52-105）：
// 服务接口只有 executeCommand。注册/元数据/列表都归 CommandsRegistry（模块级单例）。
// - 未注册/异常 → 返回 invalid QVariant（对位 Promise.reject / undefined）
//   + 经 onUnexpectedError 上报（对位基准调用方的 catch 错误通道）。
// - 成功 → 返回 handler 的有效 QVariant（对位 Promise.resolve(result)）。
QVariant CommandService::executeCommand(const QString &id, const QVariantMap &args)
{
    if (id.isEmpty())
    {
        nextpilot::plotscope::foundation::onUnexpectedError(std::runtime_error("empty command id"));
        return QVariant();
    }
    QString error;
    const QVariant out = m_registry.executeById(id, args, &error);
    if (!out.isValid())
    {
        nextpilot::plotscope::foundation::onUnexpectedError(std::runtime_error(error.toStdString()));
        return QVariant();
    }
    return out;
}

} // namespace nextpilot::plotscope::commands
