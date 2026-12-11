#pragma once

// W50-5：内置文本编辑器（对位基准 TextFileEditor / viewType `workbench.editor.text`）的兜底装配。
//
// 基准里文本编辑器是 EditorPane（files.contribution.ts 装配 TextFileEditorTracker），
// 不在 EditorResolverService 的 customEditor 表里；本仓没有 EditorPane 注册表，用
// `registerEditor(editor, provider)` 代替（已登记的形态差异）。两者合并成一张表之后，
// 「产品里 Scintilla 是唯一的文本编辑器」与「裸壳仍要能开文件」只能靠装配裁决，故把
// 文本编辑器 provider 从 ExplorerViewletViewsContribution 里拆出来单独装配：
//
// - 阶段取 BlockRestore（Ready），晚于所有 BlockStartup 贡献，Scintilla 一定已注册；
// - 装配前先问 EditorResolverService：本地文件是否已有 Default 优先的编辑器。
//   有（Scintilla）就让位——`Reopen Editor With…` 里不会再出现第二个「文本编辑器」；
//   没有（裸壳）就兜底注册，双击文件仍能打开。
//
// 这不是新注册机制：仍走同一个 registerEditor，只是把「内置编辑器是否装配」变成
// 由已装配的 Default 编辑器决定的运行期裁决。

#include "workbench/common/contributions.h"
#include "base/common/lifecycle.h"
#include "platform/instantiation/common/instantiation.h"

#include <memory>

namespace nextpilot::plotscope::workbench {
class CustomTextEditorProvider;
class EditorResolverService;
}

namespace nextpilot::plotscope::base {
class IDisposable;
}

namespace nextpilot::plotscope::workbench::files {

// 内置文本编辑器是否该让位：本地文件已有 Default 优先的编辑器（产品里的 Scintilla，
// selector 为 scheme=file）时返回 true。判据只认"按 scheme=file 接管全部本地文件"的
// Default 声明——按单一后缀/mime 声明的编辑器（.csv/.plt/.raw 等）不参与这条裁决。
bool defaultFileEditorPresent(const nextpilot::plotscope::workbench::EditorResolverService *resolver);

class TextEditorFallbackContribution final : public nextpilot::plotscope::workbench::IWorkbenchContribution,
                                             public nextpilot::plotscope::base::IDisposable
{
public:
    explicit TextEditorFallbackContribution(const nextpilot::plotscope::instantiation::ServicesAccessor &accessor);
    ~TextEditorFallbackContribution() override;

    // IDisposable：撤销 provider 注册并释放 provider。
    void dispose() override;

private:
    std::unique_ptr<nextpilot::plotscope::workbench::CustomTextEditorProvider> m_provider;
    std::unique_ptr<nextpilot::plotscope::base::IDisposable> m_registration;
};

} // namespace nextpilot::plotscope::workbench::files
