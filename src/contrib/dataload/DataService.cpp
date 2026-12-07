#include "DataService.h"

namespace nextpilot::plotscope::data {

namespace {
DataService *g_dataService = nullptr;
}

DataService::DataService() : m_pipeline(m_datasets), m_orchestrator(m_datasets, m_sources, m_pipeline)
{
    // m_datasets / m_sources / m_derived 构造即挂全局 registryTree()，不传树。
}

DataService::~DataService()
{
    if (g_dataService == this)
        g_dataService = nullptr;
}

DataService *dataService() { return g_dataService; }

void setDataService(DataService *service) { g_dataService = service; }

} // namespace nextpilot::plotscope::data
