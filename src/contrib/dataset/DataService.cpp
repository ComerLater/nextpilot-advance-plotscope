#include "DataService.h"

namespace nextpilot::plotscope::data {

namespace {
DataService *g_dataService = nullptr;
}

DataService::DataService()
    : m_datasets(m_tree), m_sources(m_tree), m_pipeline(m_datasets), m_orchestrator(m_datasets, m_sources, m_pipeline)
{
}

DataService::~DataService()
{
    if (g_dataService == this)
        g_dataService = nullptr;
}

DataService *dataService() { return g_dataService; }

void setDataService(DataService *service) { g_dataService = service; }

} // namespace nextpilot::plotscope::data
