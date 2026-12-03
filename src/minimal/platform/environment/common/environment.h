#pragma once

// VSCode `IEnvironmentService`（platform/environment/common/environment.ts）的最小对位。
//
// 只读环境事实：应用目录、用户数据目录、扩展目录、开发模式。
// 官方接口把 appName/appVersion 归 productService，本服务不含这些字段。
// 所有值由构造参数注入（不读全局 getenv / QCoreApplication），headless 可测、
// 跨进程可复现。纯接口，无 QObject。

#include "platform/instantiation/common/ServiceIdentifier.h"

#include <QString>

namespace nextpilot::plotscope::environment {

class IEnvironmentService
{
public:
    virtual ~IEnvironmentService() = default;

    virtual QString appRoot() const = 0;       // 安装根目录
    virtual QString userDataDir() const = 0;   // 用户数据目录（设置/缓存）
    virtual QString extensionsDir() const = 0; // 外部扩展扫描根
    virtual bool isDevelopment() const = 0;
};

// 由注入值构造的环境面。目录一律按给定值保存（不去改磁盘、不读环境变量），
// 调用方（组合根）负责传入 ProductConfiguration / 运行参数的实际值。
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

namespace nextpilot::plotscope::instantiation {
template <> struct ServiceTypeTag<environment::IEnvironmentService>
{
    static QString value() { return QStringLiteral("vscode.environment"); }
};
} // namespace nextpilot::plotscope::instantiation

// 服务标识（对位 VSCode 各服务文件内 Extensions 常量；去 k 前缀）。
namespace nextpilot::plotscope::workbench {
namespace Extensions {
constexpr ::nextpilot::plotscope::instantiation::ServiceIdentifier<
    ::nextpilot::plotscope::environment::IEnvironmentService>
    EnvironmentService{"vscode.environment"};
} // namespace Extensions
} // namespace nextpilot::plotscope::workbench
