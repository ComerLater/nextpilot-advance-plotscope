#include "platform/environment/common/environment.h"

namespace nextpilot::plotscope::environment {

EnvironmentService::EnvironmentService(Options options) : m_options(std::move(options)) {}

} // namespace nextpilot::plotscope::environment
