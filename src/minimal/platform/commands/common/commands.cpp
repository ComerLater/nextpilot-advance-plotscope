#include "platform/commands/common/commands.h"

#include <QDebug>

#include <exception>

namespace nextpilot::plotscope::commands {

bool CommandsRegistry::registerCommand(const QString &id, CommandHandler handler)
{
    if (id.isEmpty() || !handler || m_handlers.contains(id) || m_accessorHandlers.contains(id))
        return false; // 先到者为准（VSCode CommandsRegistry 同口径）
    m_handlers.insert(id, std::move(handler));
    return true;
}

bool CommandsRegistry::registerCommand(const QString &id, AccessorCommandHandler handler)
{
    if (id.isEmpty() || !handler || m_handlers.contains(id) || m_accessorHandlers.contains(id))
        return false;
    m_accessorHandlers.insert(id, std::move(handler));
    return true;
}

bool CommandsRegistry::unregisterCommand(const QString &id)
{
    const int a = m_handlers.remove(id);
    const int b = m_accessorHandlers.remove(id);
    return a + b > 0;
}

bool CommandsRegistry::hasHandler(const QString &id) const
{
    return m_handlers.contains(id) || m_accessorHandlers.contains(id);
}

QVariant CommandsRegistry::executeById(const QString &id, const QVariantMap &args, QString *error) const
{
    // 对位基准 `_tryExecuteCommand`（commandService.ts:92-105）：
    //   - 未注册：Promise.reject(new Error(`command '${id}' not found`)) → C++ 返回 invalid QVariant
    //   - handler 抛异常：catch → re-reject → C++ 返回 invalid QVariant，消息经 error 带回
    //   - 成功：Promise.resolve(result) → C++ 返回有效 QVariant
    // registerAction2 通道优先：handler 首参需要 ServicesAccessor（对位 VSCode）。
    const auto aIt = m_accessorHandlers.constFind(id);
    const auto it = m_handlers.constFind(id);
    if (aIt == m_accessorHandlers.constEnd() && it == m_handlers.constEnd())
    {
        if (error)
            *error = QStringLiteral("command '%1' not found").arg(id);
        return QVariant();
    }
    try
    {
        if (aIt != m_accessorHandlers.constEnd())
        {
            const ::nextpilot::plotscope::instantiation::ServicesAccessor accessor =
                m_accessorProvider ? m_accessorProvider() : ::nextpilot::plotscope::instantiation::ServicesAccessor{};
            return (*aIt)(accessor, args);
        }
        return (*it)(args);
    }
    catch (const std::exception &e)
    {
        if (error)
            *error = QString::fromUtf8(e.what());
        return QVariant();
    }
}

QStringList CommandsRegistry::commandIds() const
{
    QStringList out;
    for (auto it = m_handlers.constBegin(); it != m_handlers.constEnd(); ++it)
        out.append(it.key());
    for (auto it = m_accessorHandlers.constBegin(); it != m_accessorHandlers.constEnd(); ++it)
        out.append(it.key());
    out.sort();
    out.removeDuplicates();
    return out;
}

bool CommandsRegistry::addCommandMetadata(const ICommandMetadata &metadata)
{
    // 元数据按 command id 唯一；菜单项可用 actionId 共享同一命令而不重复元数据。
    if (metadata.id.isEmpty() || metadata.title.isEmpty() || getCommandMetadata(metadata.id))
        return false;
    m_metadata.append(metadata);
    return true;
}

int CommandsRegistry::removeCommandMetadata(const QString &owner)
{
    int removed = 0;
    for (int i = static_cast<int>(m_metadata.size()) - 1; i >= 0; --i)
        if (m_metadata.at(i).provider == owner)
        {
            m_metadata.removeAt(i);
            ++removed;
        }
    return removed;
}

const ICommandMetadata *CommandsRegistry::getCommandMetadata(const QString &id) const
{
    for (const ICommandMetadata &metadata : m_metadata)
        if (metadata.id == id)
            return &metadata;
    return nullptr;
}

bool CommandsRegistry::execute(const QString &id, QString *error)
{
    // VSCode 口径：命令的可执行面就是它的 handler；条件由菜单元数据在入口求值。
    // 有 handler 即视为已执行（结果有效性由调用方按需读取）。
    const bool found = hasHandler(id);
    (void)executeById(id, {}, error);
    return found;
}

CommandsRegistry &commandsRegistry()
{
    static CommandsRegistry instance;
    return instance;
}

} // namespace nextpilot::plotscope::commands
