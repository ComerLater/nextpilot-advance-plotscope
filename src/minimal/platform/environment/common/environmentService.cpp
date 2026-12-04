#include "platform/environment/common/environmentService.h"

namespace nextpilot::plotscope::environment {

EnvironmentService::EnvironmentService(Options options) : m_options(std::move(options)) {}

} // namespace nextpilot::plotscope::environment
