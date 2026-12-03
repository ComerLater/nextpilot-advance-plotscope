#pragma once

#include "workbench/common/contributions.h"
#include "base/common/lifecycle.h"
#include "platform/instantiation/common/instantiation.h"

#include <memory>

namespace nextpilot::plotscope::base {
class IDisposable;
}
namespace nextpilot::plotscope::workbench {
class EditorResolverService;
}
namespace nextpilot::plotscope::script {
class LuaEditorProvider;
}

namespace nextpilot::plotscope::script {

class ScriptingContribution final : public nextpilot::plotscope::workbench::IWorkbenchContribution,
                                    public nextpilot::plotscope::base::IDisposable
{
public:
    // ctor 经 ServicesAccessor 取依赖并完成装配（原 initialize 逻辑并入构造）。
    explicit ScriptingContribution(const nextpilot::plotscope::instantiation::ServicesAccessor &accessor);
    ~ScriptingContribution() override = default;

    // IDisposable：反激活时撤销声明与 provider。
    void dispose() override;

private:
    nextpilot::plotscope::workbench::EditorResolverService *m_registry = nullptr;
    std::unique_ptr<LuaEditorProvider> m_provider;
    std::unique_ptr<nextpilot::plotscope::base::IDisposable> m_registration;
};

} // namespace nextpilot::plotscope::script
