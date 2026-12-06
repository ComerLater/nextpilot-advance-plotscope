#include "DataService.h"

namespace nextpilot::plotscope::data {

namespace {
DataService *g_dataService = nullptr;
}

DataService::DataService()
    : m_datasets(m_tree), m_sources(m_tree), m_pipeline(m_datasets), m_orchestrator(m_datasets, m_sources, m_pipeline)
{
    // m_derived 用成员初始化器绑定 m_tree（声明顺序在 m_tree 之后）。
}

DataService::~DataService()
{
    if (g_dataService == this)
        g_dataService = nullptr;
}

DataService *dataService() { return g_dataService; }

void setDataService(DataService *service) { g_dataService = service; }

} // namespace nextpilot::plotscope::data
