#include "DataService.h"

#include "platform/instantiation/common/extensions.h"

namespace nextpilot::plotscope::data {

namespace {
DataService *g_dataService = nullptr;
}

DataService::DataService(nextpilot::plotscope::rec::Recorders *recorders)
    : m_pipeline(m_datasets), m_orchestrator(m_datasets, m_sources, m_pipeline, recorders)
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

// 对位 VSCode：IDataService 走 registerSingleton 进 DI 容器，容器经契约借出实例、不接管所有权。
// 工厂与进程级访问器 dataService() 共享同一份实例：命令 handler 经 serviceFrom(accessor)
// 优先从容器取（生产路径真实消费契约）；UI widget 与单测栈式实例经访问器取。
// 两条路径恒为同一实例，不存在双份 DataService。
//
// 自注册 TU：静态对象在加载期把服务塞进容器（对位 VSCode 的模块副作用导入）。
// 构造函数标 noexcept 满足 clang-tidy 23 的 bugprone-throwing-static-initialization：
// 这里只登记 descriptor、不实例化 DataService，正常路径不抛；极端分配失败按 terminate
// 处理，与仓库其它静态 Registrar（DatasetTextModelService.cpp 三处）同款。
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
                    // 生产路径由 DataContribution 构造 m_serviceOwner 并 setDataService 注入，
                    // 此时 g_dataService 非空、不会走下面的兜底分支（正常启动下本 lambda 只借出）。
                    // 兜底分支仅为"容器在 contribution 装配前被取用"的边界保留：make_unique()
                    // .release() 构造失败以异常上报（不用裸 new，满足 clang-tidy 23 的
                    // bugprone-unhandled-exception-at-new）；此实例挂在进程级访问器 g_dataService，
                    // 生命周期到进程退出、不显式 delete（与进程级单例同寿），容器只借出不 delete。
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
