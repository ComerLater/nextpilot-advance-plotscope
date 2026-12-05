#include "cliCommands.h"

namespace nextpilot::plotscope::code::cli {

std::unique_ptr<base::IDisposable> CliCommandsRegistry::registerCommand(const CliCommand &command)
{
    if (command.flag.isEmpty() || !command.handler)
        return base::toDisposable([] {});
    m_commands.insert(command.flag, command);
    // 贡献命令进程级常驻；dispose 只注销本 flag（对位 registerCommand 的撤销语义）。
    auto *self = this;
    const QString flag = command.flag;
    return base::toDisposable([self, flag]() { self->m_commands.remove(flag); });
}

const CliCommand *CliCommandsRegistry::find(const QString &flag) const
{
    const auto it = m_commands.constFind(flag);
    return it == m_commands.constEnd() ? nullptr : &it.value();
}

QStringList CliCommandsRegistry::flags() const
{
    QStringList out = m_commands.keys();
    out.sort();
    return out;
}

CliCommandsRegistry &cliCommandsRegistry()
{
    static CliCommandsRegistry registry;
    return registry;
}

} // namespace nextpilot::plotscope::code::cli
