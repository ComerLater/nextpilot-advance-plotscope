#include "platform/commands/common/commands.h"

#include <QDebug>

#include <exception>

namespace nextpilot::plotscope::commands {

std::unique_ptr<::nextpilot::plotscope::base::IDisposable>
CommandsRegistry::addEntry(const QString &id, std::variant<CommandHandler, AccessorCommandHandler> handler)
{
    if (id.isEmpty())
        return nullptr;

    // 对位 VSCode `this._commands.get(id)!.unshift(command)`：新注册插链表头，
    // 执行取头即"后注册优先"。同一 id 可有多条，各自持 token。
    const quint64 token = m_state->nextToken++;
    m_state->commands[id].prepend(CommandEntry{token, std::move(handler)});

    for (const auto &listener : m_state->registerListeners)
        listener.second(id);

    // 句柄只捕获 state + token：dispose 摘掉本次那一条（对位 `removeFn()`）。
    // 捕获 shared_ptr 而非 this，栈上 registry 析构后 dispose 仍安全。
    auto state = m_state;
    return ::nextpilot::plotscope::base::toDisposable([state, id, token]() {
        auto it = state->commands.find(id);
        if (it == state->commands.end())
            return;
        QList<CommandEntry> &list = it.value();
        for (int i = 0; i < list.size(); ++i)
        {
            if (list.at(i).token == token)
            {
                list.removeAt(i);
                break;
            }
        }
        if (list.isEmpty())
            state->commands.remove(id);
    });
}

std::unique_ptr<::nextpilot::plotscope::base::IDisposable> CommandsRegistry::registerCommand(const QString &id,
                                                                                             CommandHandler handler)
{
    if (!handler)
        return nullptr;
    return addEntry(id, std::move(handler));
}

std::unique_ptr<::nextpilot::plotscope::base::IDisposable>
CommandsRegistry::registerCommand(const QString &id, AccessorCommandHandler handler)
{
    if (!handler)
        return nullptr;
    return addEntry(id, std::move(handler));
}

bool CommandsRegistry::unregisterCommand(const QString &id)
{
    // 兼容入口：整批撤销（对位历史调用点；新代码用返回句柄精确撤销）。
    return m_state->commands.remove(id) > 0;
}

bool CommandsRegistry::hasHandler(const QString &id) const
{
    return m_state->commands.contains(id) && !m_state->commands.value(id).isEmpty();
}

std::unique_ptr<::nextpilot::plotscope::base::IDisposable>
CommandsRegistry::onDidRegisterCommand(RegisterListener listener)
{
    if (!listener)
        return nullptr;
    const quint64 token = m_state->nextToken++;
    m_state->registerListeners.append({token, std::move(listener)});
    auto state = m_state;
    return ::nextpilot::plotscope::base::toDisposable([state, token]() {
        for (int i = 0; i < state->registerListeners.size(); ++i)
            if (state->registerListeners.at(i).first == token)
            {
                state->registerListeners.removeAt(i);
                break;
            }
    });
}

const CommandEntry *CommandsRegistry::getCommand(const QString &id) const
{
    auto it = m_state->commands.constFind(id);
    if (it == m_state->commands.constEnd() || it.value().isEmpty())
        return nullptr;
    return &it.value().first(); // 链表头 = 当前生效（后注册优先）
}

QStringList CommandsRegistry::getCommands() const
{
    QStringList out;
    for (auto it = m_state->commands.constBegin(); it != m_state->commands.constEnd(); ++it)
        if (!it.value().isEmpty())
            out.append(it.key());
    out.sort();
    return out;
}

int CommandsRegistry::count() const
{
    int n = 0;
    for (auto it = m_state->commands.constBegin(); it != m_state->commands.constEnd(); ++it)
        n += it.value().size();
    return n;
}

QVariant CommandsRegistry::executeById(const QString &id, const QVariantMap &args, QString *error) const
{
    // 对位基准 `_tryExecuteCommand`（commandService.ts:92-105）：
    //   - 未注册：Promise.reject(new Error(`command '${id}' not found`)) → C++ 返回 invalid QVariant
    //   - handler 抛异常：catch → re-reject → C++ 返回 invalid QVariant，消息经 error 带回
    //   - 成功：Promise.resolve(result) → C++ 返回有效 QVariant
    // 对位基准 `getCommand(id) { return Iterable.first(list); }`：取链表头，后注册优先。
    const auto it = m_state->commands.constFind(id);
    if (it == m_state->commands.constEnd() || it.value().isEmpty())
    {
        if (error)
            *error = QStringLiteral("command '%1' not found").arg(id);
        return QVariant();
    }
    try
    {
        return std::visit(
            [this, &args](const auto &handler) -> QVariant {
                using Handler = std::decay_t<decltype(handler)>;
                if constexpr (std::is_same_v<Handler, AccessorCommandHandler>)
                {
                    const ::nextpilot::plotscope::instantiation::ServicesAccessor accessor =
                        m_accessorProvider ? m_accessorProvider()
                                           : ::nextpilot::plotscope::instantiation::ServicesAccessor{};
                    return handler(accessor, args);
                }
                else
                {
                    return handler(args);
                }
            },
            it.value().first().handler);
    }
    catch (const std::exception &e)
    {
        if (error)
            *error = QString::fromUtf8(e.what());
        return QVariant();
    }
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
