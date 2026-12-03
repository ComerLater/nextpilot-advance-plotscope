#include "platform/commands/common/commands.h"

#include <QDebug>

namespace nextpilot::plotscope::commands {

ContextKeyExpr CommandsRegistry::compileCached(const QString &source, QString *error)
{
    const auto it = m_whenCache.constFind(source);
    if (it != m_whenCache.constEnd())
        return it.value();

    const ContextKeyExpr compiled = ContextKeyExpr::compile(source, error);
    m_whenCache.insert(source, compiled);
    ++m_parseCount;
    return compiled;
}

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

bool CommandsRegistry::executeById(const QString &id, const QVariantMap &args,
                                   nextpilot::plotscope::foundation::Result<QVariant> *out, QString *error) const
{
    // registerAction2 通道优先：handler 首参需要 ServicesAccessor（对位 VSCode）。
    const auto aIt = m_accessorHandlers.constFind(id);
    if (aIt != m_accessorHandlers.constEnd())
    {
        const ::nextpilot::plotscope::instantiation::ServicesAccessor accessor =
            m_accessorProvider ? m_accessorProvider() : ::nextpilot::plotscope::instantiation::ServicesAccessor{};
        const nextpilot::plotscope::foundation::Result<QVariant> result = (*aIt)(accessor, args);
        if (out)
            *out = result;
        if (!result.ok() && error)
            *error = result.error().message;
        return result.ok();
    }
    const auto it = m_handlers.constFind(id);
    if (it == m_handlers.constEnd())
    {
        if (error)
            *error = QStringLiteral("命令未注册 handler: %1").arg(id);
        return false;
    }
    const nextpilot::plotscope::foundation::Result<QVariant> result = (*it)(args);
    if (out)
        *out = result;
    if (!result.ok() && error)
        *error = result.error().message;
    return result.ok();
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

bool CommandsRegistry::addCommandMetadata(const CommandMetadata &metadata)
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

const CommandMetadata *CommandsRegistry::getCommandMetadata(const QString &id) const
{
    for (const CommandMetadata &metadata : m_metadata)
        if (metadata.id == id)
            return &metadata;
    return nullptr;
}

void CommandsRegistry::setContextValue(const QString &key, const QVariant &value)
{
    m_context.set(ContextKeyScope::Global, key, value);
}

void CommandsRegistry::setContextValue(ContextKeyScope scope, const QString &key, const QVariant &value)
{
    m_context.set(scope, key, value);
}

QVariant CommandsRegistry::contextValue(const QString &key) const { return m_context.getValue(key); }

void CommandsRegistry::clearContext() { m_context.clearAll(); }

bool CommandsRegistry::execute(const QString &id, QString *error)
{
    // VSCode 口径：命令的可执行面就是它的 handler；条件由菜单元数据在入口求值。
    nextpilot::plotscope::foundation::Result<QVariant> out{QVariant()};
    return executeById(id, {}, &out, error);
}

ContextKeyExpr CommandsRegistry::whenExpr(const QString &source, QString *error)
{
    return compileCached(source, error);
}

CommandsRegistry &commandsRegistry()
{
    static CommandsRegistry instance;
    return instance;
}

} // namespace nextpilot::plotscope::commands
