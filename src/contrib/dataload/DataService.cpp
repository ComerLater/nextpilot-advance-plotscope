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
//
// 自注册 TU：静态对象在加载期把服务塞进容器（对位 VSCode 的模块副作用导入）。
// 构造函数标 noexcept——registerSingleton 只是往 registry 塞 descriptor，不抛异常；
// 同时满足 clang-tidy 23 的 bugprone-throwing-static-initialization（静态初始化不可抛）。
struct DataServiceRegistrar
{
    DataServiceRegistrar() noexcept
    {
        using instantiation::registerSingleton;
        using instantiation::ServicesAccessor;
        // 实例所有权在 DataContribution / 单测装配点，容器只经契约暴露它（对位 VSCode
        // ServiceCollection.set(id, instance) 的借出语义），故用 ExternalDescriptor 不 delete。
        std::shared_ptr<const instantiation::IDescriptor> descriptor =
            std::make_shared<instantiation::ExternalDescriptor<IDataService>>(
                [](const ServicesAccessor &) -> IDataService * {
                    // make_unique().release()：构造失败以异常上报（不用裸 new，满足
                    // clang-tidy 23 的 bugprone-unhandled-exception-at-new）；所有权照旧
                    // 在线程安全的进程级访问器 g_dataService，容器只借出不 delete。
                    if (!g_dataService)
                        g_dataService = std::make_unique<DataService>().release();
                    return g_dataService;
                });
        registerSingleton(kDataServiceId, descriptor);
    }
};
[[maybe_unused]] const DataServiceRegistrar g_dataServiceRegistered;

} // namespace

} // namespace nextpilot::plotscope::data
