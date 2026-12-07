#pragma once

namespace nextpilot::plotscope::byteio {

// 把内置入口/出口类型登记进 InletRegistry / OutletRegistry。
//
// 为什么放在编排层（dataset/ingest）而不是 common：机制层不认识具体类型，实现也不该
// 自己往全局表里塞自己；谁把这条链装起来、谁知道有哪些实现，谁登记。
//
// 幂等：重复调用只生效一次（登记表本身先到者为准，免费得到幂等）。
// headless 也走这里——CLI 只装编排器，不装面板，链路完全一样。
void registerBuiltinInlets();
void registerBuiltinOutlets();

} // namespace nextpilot::plotscope::byteio
