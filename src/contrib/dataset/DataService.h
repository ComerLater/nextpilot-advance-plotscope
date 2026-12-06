#pragma once

// 数据中枢：进程级持有 RegistryTree 与 DatasetRegistry，以及摄取三件套
// （SourceRegistry / IngestPipeline / IngestOrchestrator）。
// 对位 VSCode 模块级单例形态（INSTANCE）：不进 minimal 的 serviceCollection，
// 由 DataContribution 首次实例化时创建，工作台销毁时释放。
// 模块与扩展都不拥有数据，只经 registry 访问——装卸 contribution 不牵连数据。

#include "DatasetRegistry.h"
#include "IngestOrchestrator.h"
#include "IngestPipeline.h"
#include "RegistryTree.h"
#include "SourceRegistry.h"

namespace nextpilot::plotscope::data {

class DataService
{
public:
    DataService();
    ~DataService();

    nextpilot::plotscope::dataset::DatasetRegistry &datasets() { return m_datasets; }
    const nextpilot::plotscope::dataset::DatasetRegistry &datasets() const { return m_datasets; }
    nextpilot::plotscope::dataset::SourceRegistry &sources() { return m_sources; }
    nextpilot::plotscope::context::IngestPipeline &pipeline() { return m_pipeline; }
    nextpilot::plotscope::context::IngestOrchestrator &orchestrator() { return m_orchestrator; }
    nextpilot::plotscope::workbench::RegistryTree &tree() { return m_tree; }

private:
    // 声明顺序 = 构造顺序：tree 先于各 registry，pipeline 依赖 datasets，orchestrator 依赖前三者。
    nextpilot::plotscope::workbench::RegistryTree m_tree;
    nextpilot::plotscope::dataset::DatasetRegistry m_datasets;
    nextpilot::plotscope::dataset::SourceRegistry m_sources;
    nextpilot::plotscope::context::IngestPipeline m_pipeline;
    nextpilot::plotscope::context::IngestOrchestrator m_orchestrator;
};

// 进程级访问器（对位 VSCode 模块级 INSTANCE 形态，非其 Registry.as 服务定位器）；
// 未初始化返回 nullptr。这是 PlotScope 领域扩展，非 VSCode 既有机制。
DataService *dataService();
// 由 DataContribution 在创建/销毁时设置；设置即覆盖全局指针。
// 销毁方须自行确认 dataService()==自身指针后才清空，避免多实例互相踩踏。
void setDataService(DataService *service);

} // namespace nextpilot::plotscope::data
