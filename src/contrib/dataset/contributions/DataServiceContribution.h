#pragma once

// 数据中枢宿主贡献：只负责进程级 DataService 的生与死。
// 构造时创建中枢并把全局访问器指向它，dispose 时按存活栈回退交给上一个存活者。
// 命令、Ribbon、状态栏都不在这里——它们各自有独立贡献类（见同目录其它文件）。
// 对位 VSCode 内置 workbench contribution：构造函数注入 ServicesAccessor，
// 运行层注册拿 IDisposable，dispose 精确撤销。

#include "base/common/lifecycle.h"
#include "workbench/common/contributions.h"

#include <memory>

namespace nextpilot::plotscope::data {
class DataService;
} // namespace nextpilot::plotscope::data

namespace nextpilot::plotscope::contrib::data {

class DataServiceContribution final : public nextpilot::plotscope::workbench::IWorkbenchContribution,
                                      public nextpilot::plotscope::base::IDisposable
{
public:
    using ServicesAccessor = nextpilot::plotscope::instantiation::ServicesAccessor;
    explicit DataServiceContribution(const ServicesAccessor &accessor);
    ~DataServiceContribution() override;

    DataServiceContribution(const DataServiceContribution &) = delete;
    DataServiceContribution &operator=(const DataServiceContribution &) = delete;

    void dispose() override;

private:
    void unregister();

    // 中枢随本贡献生命周期：进程级访问器指向它，dispose 时一并释放。
    std::unique_ptr<nextpilot::plotscope::data::DataService> m_serviceOwner;
    bool m_registered = false;
};

} // namespace nextpilot::plotscope::contrib::data
