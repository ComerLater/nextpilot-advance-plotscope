#pragma once

// VSCode `platform/environment/common/environmentService.ts`：EnvironmentService 实现（接口在 environment.h）。
#include "platform/environment/common/environment.h"

namespace nextpilot::plotscope::environment {

class EnvironmentService final : public IEnvironmentService
{
public:
    struct Options
    {
        QString appRoot;
        QString userDataDir;
        QString extensionsDir;
        bool isDevelopment = false;
    };
    explicit EnvironmentService(Options options);
    QString appRoot() const override { return m_options.appRoot; }
    QString userDataDir() const override { return m_options.userDataDir; }
    QString extensionsDir() const override { return m_options.extensionsDir; }
    bool isDevelopment() const override { return m_options.isDevelopment; }

private:
    const Options m_options;
};

} // namespace nextpilot::plotscope::environment
