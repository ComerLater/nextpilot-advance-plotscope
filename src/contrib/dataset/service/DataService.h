#pragma once

// 数据中枢：进程级持有 DatasetRegistry（表本体）与 SourceRegistry，以及摄取三件套
// （IngestPipeline / IngestOrchestrator）与派生/实时/录制宿主。
// 对位 VSCode 模块级单例形态（INSTANCE）：不进 minimal 的 serviceCollection，
// 由 DataServiceContribution 首次实例化时创建，工作台销毁时释放。
// 注册树归 contrib 层公共的 registryTree()（见 common/registry/registryTree.h）；
// 节点构造自动挂树，本中枢不持有树。

#include "DatasetRegistry.h"
#include "DerivedSeriesStore.h"
#include "recording/RecordSessionManager.h"
#include "IngestOrchestrator.h"
#include "LiveSession.h"
#include "IngestPipeline.h"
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
    // 派生序列宿主（data.derive/data.filter/data.state 的只读结果）：不写回原始
    // dataset，注册到树上供数据树 data.derive.list 与画布通道名穿透读取。
    nextpilot::plotscope::context::DerivedSeriesStore &derived() { return m_derived; }
    // 实时流会话宿主（UDP/TCP 等）：与数据源同生命周期，命令面经此访问。
    nextpilot::plotscope::dataset::LiveSessionManager &live() { return m_live; }
    // 录制会话宿主（sink 层）：多路录制（raw/mcap × file/udp）进程级持有。
    nextpilot::plotscope::rec::RecordSessionManager &record() { return m_record; }

private:
    // 声明顺序 = 构造顺序：pipeline 依赖 datasets，orchestrator 依赖前三者。
    nextpilot::plotscope::dataset::DatasetRegistry m_datasets;
    nextpilot::plotscope::dataset::SourceRegistry m_sources;
    nextpilot::plotscope::context::DerivedSeriesStore m_derived;
    nextpilot::plotscope::context::IngestPipeline m_pipeline;
    nextpilot::plotscope::context::IngestOrchestrator m_orchestrator;
    nextpilot::plotscope::dataset::LiveSessionManager m_live{this};
    nextpilot::plotscope::rec::RecordSessionManager m_record;
};

// 进程级访问器（对位 VSCode 模块级 INSTANCE 形态，非其 Registry.as 服务定位器）；
// 未初始化返回 nullptr。这是 PlotScope 领域扩展，非 VSCode 既有机制。
DataService *dataService();
// 由 DataServiceContribution 在创建/销毁时设置；设置即覆盖全局指针。
// 销毁方须自行确认 dataService()==自身指针后才清空，避免多实例互相踩踏。
void setDataService(DataService *service);

} // namespace nextpilot::plotscope::data
