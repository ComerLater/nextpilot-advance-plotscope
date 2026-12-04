#pragma once

#include "workbench/common/contributions.h"
#include <memory>
#include "base/common/lifecycle.h"

#include <QStringList>

// 协议模块：把协议库 的纯逻辑能力（新建/打开/校验 .psproto +
// SPI v2 自定义协议解析）以 UI 入口的形式贡献到"协议"Ribbon 页。
//
// 它不认识任何 Widgets：只声明 UiAction（纯数据）。真正的对话框由外壳按 action id
// 特判弹出（复用 ProtocolEditorDialog / ProtocolInspectorDialog），因此 CLI/headless
// 装载本模块也不会引入 Qt Widgets。
namespace nextpilot::plotscope::host {
class ProtocolIntentHandler;
}

namespace nextpilot::plotscope::workbench {
class ICommands;
}

class ProtocolModule final : public nextpilot::plotscope::workbench::IWorkbenchContribution
{
    Q_OBJECT
public:
    static nextpilot::plotscope::workbench::IExtensionDescription extensionDescription();
    static nextpilot::plotscope::workbench::IWorkbenchContribution *create();

    nextpilot::plotscope::workbench::IExtensionDescription description() const override;
    void initialize(nextpilot::plotscope::instantiation::InstantiationService &services) override;
    nextpilot::plotscope::workbench::IExtensionContributions contributes() const override;

private:
    // 协议意图处理器（校验/试算/模板库）：headless 也注册，GUI 按钮最终也走它。
    nextpilot::plotscope::workbench::ProtocolIntentHandler *m_handler = nullptr;

    // 卸载时按 id 注销本模块注册的命令，避免命令表指向已销毁 handler。
    void onDetach() override;
    nextpilot::plotscope::workbench::ICommands *m_cmds = nullptr;
    // 持有 registerCommand 返回的 IDisposable：dispose 即撤销本次注册（基准 1:1 撤销机制）。
    QList<std::shared_ptr<base::IDisposable>> m_commandRegistrations;
};

Q_DECLARE_INTERFACE(ProtocolModule, "nextpilot.ps.ProtocolModule/1.0")
