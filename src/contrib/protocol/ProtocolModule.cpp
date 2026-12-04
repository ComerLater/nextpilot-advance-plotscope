#include "contrib/common/result.h"
#include "ProtocolModule.h"
#include "ExtensionRegistration.h"
#include "Intent.h"

#include "ProtocolIntentHandler.h"
#include "editor/browser/services/contribution.h"
#include "workbench/common/contributions.h"
#include "platform/instantiation/common/instantiationService.h"
#include "platform/commands/common/commands.h"
#include "CommandAdapter.h"

using nextpilot::plotscope::instantiation::InstantiationService;
using namespace nextpilot::plotscope::foundation;
using namespace nextpilot::plotscope::intent;
using namespace nextpilot::plotscope::workbench;
using namespace nextpilot::plotscope::parser;
using namespace nextpilot::plotscope::host;

IExtensionDescription ProtocolModule::extensionDescription()
{
    IExtensionDescription d;
    d.identifier = QStringLiteral("mod.protocol");
    d.name = QStringLiteral("协议模块");
    d.version = QStringLiteral("1.0");
    d.isBuiltin = true;
    d.activationEvents = {QStringLiteral("*")};
    return d;
}

IWorkbenchContribution *ProtocolModule::create() { return new ProtocolModule(); }

IExtensionDescription ProtocolModule::description() const { return extensionDescription(); }

void ProtocolModule::initialize(InstantiationService &services)
{
    // 纯逻辑在协议库（ps_protocol）+ SPI v2 CustomProtocolParser；
    // 模块负责把"模板校验/单帧试算/模板库"这三件界面之外也成立的事做成意图，
    // 让脚本与 CLI 不必复制一份校验逻辑，也不必经过任何对话框。
    auto *cmds = services.getService<nextpilot::plotscope::workbench::ICommands>(QStringLiteral("commandService"));
    if (!cmds)
        return;
    m_handler = new ProtocolIntentHandler(this);
    m_cmds = cmds;
    auto reg = [this](const QString &id, nextpilot::plotscope::intent::IIntentHandler *h) {
        m_commandRegistrations.append(std::shared_ptr<base::IDisposable>(
            nextpilot::plotscope::commands::commandsRegistry()
                .registerCommand(id, nextpilot::plotscope::workbench::asCommandHandler(h, id))
                .release()));
    };
    for (const QString &op : ProtocolIntentHandler::supportedOps())
        reg(op, m_handler);
}

IExtensionContributions ProtocolModule::contributes() const
{
    IExtensionContributions c;
    c.ribbonPages.append(RibbonPageDescriptor{QStringLiteral("ribbon.page.protocol"), QStringLiteral("协议"), 5});
    c.ribbonGroups.append(RibbonGroupDescriptor{QStringLiteral("ribbon.group.protocol.editor"),
                                                QStringLiteral("编辑器"), QStringLiteral("ribbon.page.protocol"), 0});
    c.ribbonGroups.append(RibbonGroupDescriptor{QStringLiteral("ribbon.group.protocol.debug"), QStringLiteral("检查"),
                                                QStringLiteral("ribbon.page.protocol"), 1});

    // 协议页"编辑器"组：新建 / 打开 / 校验 + 编辑器入口；外壳按 id 特判弹窗。
    auto add = [&c](const QString &id, const QString &label, const QString &area, const QString &icon, int order) {
        UiAction a;
        a.id = id;
        a.label = label;
        a.slotId = area;
        a.icon = icon;
        a.order = order;
        c.actions.append(a);
    };
    const QString editor = QStringLiteral("ribbon.group.protocol.editor");
    add(QStringLiteral("protocol.new"), QStringLiteral("新建协议"), editor, QStringLiteral("plus"), 0);
    add(QStringLiteral("protocol.open"), QStringLiteral("打开编辑"), editor, QStringLiteral("file_open"), 1);
    add(QStringLiteral("protocol.validate"), QStringLiteral("校验协议"), editor, QStringLiteral("check"), 2);
    add(QStringLiteral("protocol.editor"), QStringLiteral("协议编辑器"), editor, QStringLiteral("settings"), 3);
    add(QStringLiteral("app.action.protocolEditor"), QStringLiteral("协议编辑器"), editor, QStringLiteral("file_open"),
        4);
    const QString debug = QStringLiteral("ribbon.group.protocol.debug");
    add(QStringLiteral("app.action.protocolInspector"), QStringLiteral("协议检查器"), debug,
        QStringLiteral("file_open"), 0);
    return c;
}

void ProtocolModule::onDetach()
{
    for (const auto &registration : m_commandRegistrations)
        if (registration)
            registration->dispose();
    m_commandRegistrations.clear();
}

#include "ProtocolModule.moc"

PS_REGISTER_EXTENSION(ProtocolModule)
