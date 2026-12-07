#pragma once

// 数据文件查看器 Contribution：双击 *.csv / *.ulog / *.ulg 在编辑器区看表格内容。
// 对位 VSCode customEditor 贡献契约：构造注入 ServicesAccessor，运行层注册拿 IDisposable，
// dispose 精确撤销；与其它编辑器贡献同构（DataTableEditorContribution）。

#include "base/common/lifecycle.h"
#include "workbench/common/contributions.h"
#include "platform/instantiation/common/instantiation.h"

#include <memory>

namespace nextpilot::plotscope::workbench {
class EditorResolverService;
}

namespace nextpilot::plotscope::data {

class DataFileViewerProvider;

class DataFileViewerContribution final : public nextpilot::plotscope::workbench::IWorkbenchContribution,
                                         public nextpilot::plotscope::base::IDisposable
{
public:
    explicit DataFileViewerContribution(const nextpilot::plotscope::instantiation::ServicesAccessor &accessor);
    ~DataFileViewerContribution() override;

    void dispose() override;

private:
    nextpilot::plotscope::workbench::EditorResolverService *m_registry = nullptr;
    std::unique_ptr<DataFileViewerProvider> m_provider;
    std::unique_ptr<nextpilot::plotscope::base::IDisposable> m_registration;
    bool m_registered = false;
};

} // namespace nextpilot::plotscope::data
