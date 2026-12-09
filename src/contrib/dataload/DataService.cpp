#include "DataService.h"

#include "platform/instantiation/common/extensions.h"

namespace nextpilot::plotscope::data {

namespace {
DataService *g_dataService = nullptr;
}

DataService::DataService() : m_pipeline(m_datasets), m_orchestrator(m_datasets, m_sources, m_pipeline)
{
    // m_datasets / m_sources / m_derived 是纯 QObject 表，由本服务持有；
    // 旧机制曾构造即挂全局 registryTree()，已退役，改由契约显式传递。
}

DataService::~DataService()
{
    if (g_dataService == this)
        g_dataService = nullptr;
}

DataService *dataService() { return g_dataService; }

void setDataService(DataService *service) { g_dataService = service; }

namespace {

// 对位 VSCode：IDataService 走 registerSingleton 进 DI 容器，容器是唯一实例所有者。
// 工厂与进程级访问器 dataService() 共享同一份实例：命令 handler 经 serviceFrom(accessor)
// 优先从容器取（生产路径真实消费契约）；UI widget 与单测栈式实例经访问器取。
// 两条路径恒为同一实例，不存在双份 DataService。
const bool g_dataServiceRegistered = [] {
    using instantiation::registerSingleton;
    using instantiation::ServicesAccessor;
    // 实例所有权在 DataContribution / 单测装配点，容器只经契约暴露它（对位 VSCode
    // ServiceCollection.set(id, instance) 的借出语义），故用 ExternalDescriptor 不 delete。
    std::shared_ptr<const instantiation::IDescriptor> descriptor =
        std::make_shared<instantiation::ExternalDescriptor<IDataService>>(
            [](const ServicesAccessor &) -> IDataService * {
                if (!g_dataService)
                    g_dataService = new DataService();
                return g_dataService;
            });
    registerSingleton(kDataServiceId, descriptor);
    return true;
}();

} // namespace

} // namespace nextpilot::plotscope::data
