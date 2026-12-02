// Namespace.h —— 命名空间别名层（过渡态，审计 P2-14）。
//
// 本仓所有类型的全名都带组织名与产品名：`nextpilot::plotscope::…`
// （1395 处声明，2026-12-02 实测）。跨项目复用这套最小工作台时，整体改名
// 的回归成本极高（声明 + 全部引用 + `plotscope.data` 等扩展标识），因此先用
// **别名层**把前缀收敛到一处：
//
//   plotscope::base::IDisposable  ==  nextpilot::plotscope::base::IDisposable
//
// 约束（审计 P2-14）：
// - 既有声明一律不改；新代码、对外示例、跨项目文档用 `plotscope::`。
// - 需要者**显式** include 本头；不强制间接包含，避免污染所有翻译单元。
// - 不做宏重写（`#define nextpilot ...` 之类禁止），别名只做类型/命名空间引用。
// - 将来迁到中性根（让 `plotscope` 直接承载声明）时，只改这里的 alias，
//   调用方写法不变。在此之前，本头不代表"已经中性别名化"，只是过渡入口。
//
// VSCode 对位：无。VSCode 用模块路径 + 无前缀类名，不含命名空间层；
// 本条属本仓结构债，不照 VSCode 改名（见 docs/develop/vscode-alignment.md）。
#pragma once

namespace nextpilot::plotscope {
}

namespace plotscope = ::nextpilot::plotscope;
