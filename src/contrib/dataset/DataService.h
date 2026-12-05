#pragma once

// 数据中枢：进程级持有 RegistryTree 与 DatasetRegistry。
// 对位 VSCode 模块级单例（Registry.as / INSTANCE）：不进 minimal 的 serviceCollection，
// 由 DataContribution 首次实例化时创建，工作台销毁时释放。
// 模块与扩展都不拥有数据，只经 registry 访问——装卸 contribution 不牵连数据。

#include "DatasetRegistry.h"
#include "RegistryTree.h"

namespace nextpilot::plotscope::data {

class DataService
{
public:
    DataService();
    ~DataService();

    nextpilot::plotscope::dataset::DatasetRegistry &datasets() { return m_datasets; }
    const nextpilot::plotscope::dataset::DatasetRegistry &datasets() const { return m_datasets; }
    nextpilot::plotscope::workbench::RegistryTree &tree() { return m_tree; }

private:
    nextpilot::plotscope::workbench::RegistryTree m_tree;
    nextpilot::plotscope::dataset::DatasetRegistry m_datasets;
};

// 进程级访问器（对位 Registry.as）；未初始化返回 nullptr。
DataService *dataService();
// 由 DataContribution 在创建/销毁时设置；重复设置同一指针是空操作。
void setDataService(DataService *service);

} // namespace nextpilot::plotscope::data
