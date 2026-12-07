#pragma once

// 对位 VSCode platform/editor/common/editor.ts:14 IResolvableEditorModel。
// C++ 承载：纯接口。resolve() 在基准返回 Promise<void>；本仓 FFI 同步，故同步返回
// void 并置状态位，isResolved() 查询结果。方法名逐字对齐基准。
// isResolvedEditorModel 用 dynamic_cast 判定（对位基准类型守卫）。

#include "base/common/lifecycle.h"

namespace nextpilot::plotscope::editor {

// 对位基准 IResolvableEditorModel（editor.ts:14）。
class IResolvableEditorModel : public base::IDisposable
{
public:
    ~IResolvableEditorModel() override = default;

    // 对位基准 resolve(): Promise<void>。C++ 同步：执行解析并置 isResolved。
    virtual void resolve() = 0;

    // 对位基准 isResolved(): boolean。
    virtual bool isResolved() const = 0;
};

// 对位基准 isResolvedEditorModel(model)：类型守卫。
inline bool isResolvedEditorModel(const base::IDisposable *model)
{
    return dynamic_cast<const IResolvableEditorModel *>(model) != nullptr;
}

} // namespace nextpilot::plotscope::editor
