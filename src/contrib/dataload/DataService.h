#pragma once

// 数据中枢：进程级持有 DatasetRegistry（表本体）与 SourceRegistry，以及摄取三件套
// （IngestPipeline / IngestOrchestrator）与派生宿主。实时连接并入编排器
// （live/file 同一"源+解析绑定+数据集"编排）；录制路归 ps_recording 模块
// （DI 单例 rec::kRecordersService），本中枢只引用、不持有——dataload 只是引用。
//
// 装配形态（A3 契约化）：DataService 实现 IDataService 契约，由 DI 容器经
// registerSingleton(kDataServiceId, ...) 持有生命周期；调用方统一经
// ServicesAccessor::get(kDataServiceId) 取用，不再有进程级 dataService() 全局函数。

#include "IDataService.h"

namespace nextpilot::plotscope::data {

class DataService final : public IDataService
{
public:
    // recorders：录制旁路引用（ps_recording DI 单例），可空（独立测试/headless 无录制）。
    explicit DataService(nextpilot::plotscope::rec::Recorders *recorders = nullptr);
    ~DataService() override;

    nextpilot::plotscope::dataset::DatasetRegistry &datasets() override { return m_datasets; }
    const nextpilot::plotscope::dataset::DatasetRegistry &datasets() const override { return m_datasets; }
    nextpilot::plotscope::dataset::SourceRegistry &sources() override { return m_sources; }
    nextpilot::plotscope::context::IngestPipeline &pipeline() override { return m_pipeline; }
    nextpilot::plotscope::context::IngestOrchestrator &orchestrator() override { return m_orchestrator; }
    // 派生序列（data.derive/data.filter/data.state 的会话期结果）：不写回原始
    // dataset，供数据树 data.derive.list 与画布通道名穿透读取。普通运行时容器，
    // 已退役独立 DerivedSeriesStore 类/cpp（配方随 workspace sources 落 IStorageService）。
    DerivedSeriesTable &derived() override { return m_derived; }

private:
    // 声明顺序 = 构造顺序：pipeline 依赖 datasets，orchestrator 依赖前三者。
    nextpilot::plotscope::dataset::DatasetRegistry m_datasets;
    nextpilot::plotscope::dataset::SourceRegistry m_sources;
    DerivedSeriesTable m_derived;
    nextpilot::plotscope::context::IngestPipeline m_pipeline;
    nextpilot::plotscope::context::IngestOrchestrator m_orchestrator;
};

// ---- 进程级访问器：对位 VSCode `Registry.as(...)` 模块级服务定位器 ----
// 它不是"假服务本体"，而是 DI 容器的只读门面：容器经 registerSingleton 持有实例，
// 访问器与容器共享同一份（见 DataService.cpp）。setDataService 是装配/测试注入钩子。
DataService *dataService();
void setDataService(DataService *service);

// 命令 handler 的契约取数口：优先从 ServicesAccessor 取容器服务（生产路径真实消费
// IDataService 契约）；未装配容器的场景（单测栈式实例）回退进程级访问器。
// 两个来源恒为同一实例（见 DataService.cpp 工厂），因此不存在双份风险。
inline IDataService *serviceFrom(const nextpilot::plotscope::instantiation::ServicesAccessor &accessor)
{
    if (auto *svc = accessor.get(kDataServiceId))
        return svc;
    return dataService();
}

} // namespace nextpilot::plotscope::data
