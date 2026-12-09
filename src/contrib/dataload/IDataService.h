#pragma once

// 数据领域服务契约：对位 VSCode `registerSingleton(IDataService, ...)` +
// `accessor.get(IDataService)`。DataService 是 data 模块的领域聚合根，聚合
// datasets/sources/pipeline/orchestrator/derived/live/record 七个相互协作的子系统；
// 由 DI 容器持有生命周期，模块内各方从 ServicesAccessor 取用。
//
// 为什么聚合而非拆成七个服务：这七个子系统生命周期一致、相互依赖（pipeline 依赖
// datasets，orchestrator 依赖前三者）。拆散会让容器装配顺序变成隐式契约，反而更脆。
// 真正要去掉的是"进程级全局函数 + 模块自己 new"的假服务形态，而非聚合本身。

#include "platform/instantiation/common/instantiation.h"

#include "DatasetRegistry.h"
#include "SourceRegistry.h"
#include "DerivedSeriesStore.h"
#include "IngestPipeline.h"
#include "IngestOrchestrator.h"
#include "LiveSession.h"
#include "recording/RecordSessionManager.h"

namespace nextpilot::plotscope::data {

class IDataService
{
public:
    virtual ~IDataService() = default;

    virtual dataset::DatasetRegistry &datasets() = 0;
    virtual const dataset::DatasetRegistry &datasets() const = 0;
    virtual dataset::SourceRegistry &sources() = 0;
    virtual context::IngestPipeline &pipeline() = 0;
    virtual context::IngestOrchestrator &orchestrator() = 0;
    virtual context::DerivedSeriesStore &derived() = 0;
    virtual dataset::LiveSessionManager &live() = 0;
    virtual rec::RecordSessionManager &record() = 0;
};

constexpr nextpilot::plotscope::instantiation::ServiceIdentifier<IDataService> kDataServiceId{"data.service"};

} // namespace nextpilot::plotscope::data
