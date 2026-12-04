#pragma once

// VSCode `platform/environment/common/environmentService.ts`：EnvironmentService 实现（接口在 environment.h）。
#include "platform/environment/common/environment.h"

namespace nextpilot::plotscope::environment {

class EnvironmentService final : public IEnvironmentService
{
public:
    // 构造参数载体。基准 environmentService.ts 无此类（构造由 INativeEnvironmentPaths
    // 等注入），本仓为 C++ 聚合传参而立；避免裸 Options 占用通用词，取具名 IEnvironmentOptions。
    struct IEnvironmentOptions
    {
        QString appRoot;
        QString userDataDir;
        QString extensionsDir;
        bool isDevelopment = false;
    };
    explicit EnvironmentService(IEnvironmentOptions options);
    QString appRoot() const override { return m_options.appRoot; }
    QString userDataDir() const override { return m_options.userDataDir; }
    QString extensionsDir() const override { return m_options.extensionsDir; }
    bool isDevelopment() const override { return m_options.isDevelopment; }

private:
    const IEnvironmentOptions m_options;
};

} // namespace nextpilot::plotscope::environment
