#pragma once

#include "workbench/common/contributions.h"
#include <memory>
#include "base/common/lifecycle.h"

#include <QStringList>

// 分析模块：提供"分析应用调度"机制（`analysis.run` 意图）+ 分析页 gallery 入口。
//
// 它不懂业务：具体"算什么"由领域扩展（autopilot 等）注册的应用条目决定；
// 本模块只提供 gallery 外壳 + 一个通用 default 应用（把活动源通道铺成默认曲线）。
// 不依赖 Widgets：只声明 UiAction，对话框/复盘面板由外壳或领域面板承接。
namespace nextpilot::plotscope::workbench {
class ICommands;
}

class AnalysisModule final : public nextpilot::plotscope::workbench::IWorkbenchContribution
{
    Q_OBJECT
public:
    static nextpilot::plotscope::workbench::IExtensionDescription extensionDescription();
    static nextpilot::plotscope::workbench::IWorkbenchContribution *create();

    nextpilot::plotscope::workbench::IExtensionDescription description() const override;
    void initialize(nextpilot::plotscope::instantiation::InstantiationService &services) override;
    nextpilot::plotscope::workbench::IExtensionContributions contributes() const override;

private:
    class Handler;
    Handler *m_handler = nullptr;

    // 卸载时按 id 注销本模块注册的命令，避免命令表指向已销毁 handler。
    void onDetach() override;
    nextpilot::plotscope::workbench::ICommands *m_cmds = nullptr;
    // 持有 registerCommand 返回的 IDisposable：dispose 即撤销本次注册（基准 1:1 撤销机制）。
    QList<std::shared_ptr<base::IDisposable>> m_commandRegistrations;
};

Q_DECLARE_INTERFACE(AnalysisModule, "nextpilot.ps.AnalysisModule/1.0")
