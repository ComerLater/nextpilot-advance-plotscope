#pragma once

// 对位 VSCode workbench/common/contributions.ts：IWorkbenchContribution +
// IWorkbenchContributionsRegistry + WorkbenchContributionsRegistry 单文件。
// C++ 三类合一（基准同 ts），头源分离保留 contributions.cpp。

#include "platform/instantiation/common/instantiationService.h"
#include "workbench/services/lifecycle/common/lifecycle.h"

#include <QDebug>
#include <QString>
#include <QStringList>

#include <memory>
#include <vector>

// VSCode `IWorkbenchContribution` 的最小对位：同进程的工作台贡献。
//
// 贡献由 `WorkbenchContributionsRegistry` 按 LifecyclePhase 实例化；实例只拿
// 服务容器，不接触窗口/QWidget。需要自绘 UI 的贡献在 initialize 里从容器取
// 工作台服务，再按服务契约注册。
//
// 扩展宿主里的扩展不走本接口：它们实现 IExtensionService 的扩展入口。两者
// 区分开，避免把“进程内核心 contrib”和“extension host 扩展”混成一层。

namespace nextpilot::plotscope::workbench {

class IWorkbenchContribution
{
public:
    virtual ~IWorkbenchContribution() = default;

    // 注册命令、订阅服务、声明能力。不得创建窗口级 UI。
    virtual void initialize(nextpilot::plotscope::instantiation::InstantiationService &services) = 0;

    // 反激活/卸下时的清理；默认无动作。
    virtual void dispose() {}
};

} // namespace nextpilot::plotscope::workbench

namespace nextpilot::plotscope::workbench {

// 对位 VSCode `IWorkbenchContributionsRegistry`：按阶段登记/实例化同进程贡献。
class IWorkbenchContributionsRegistry
{
public:
    virtual ~IWorkbenchContributionsRegistry() = default;

    // 对位 VSCode `registerWorkbenchContribution2(id, ctor, phase)`：id 是贡献的稳定身份，
    // 重复 id 拒绝登记并返回 false；诊断按 id 定位，不靠 phase 猜。
    virtual bool registerWorkbenchContribution(
        const QString &id,
        const nextpilot::plotscope::instantiation::SyncDescriptor<IWorkbenchContribution> &descriptor,
        LifecyclePhase phase) = 0;

    virtual void instantiate(nextpilot::plotscope::instantiation::InstantiationService &services,
                             LifecyclePhase phase) = 0;
};

} // namespace nextpilot::plotscope::workbench

namespace nextpilot::plotscope::instantiation {
template <> struct ServiceTypeTag<nextpilot::plotscope::workbench::IWorkbenchContributionsRegistry>
{
    static QString value() { return QStringLiteral("workbench.contributions"); }
};
} // namespace nextpilot::plotscope::instantiation

namespace nextpilot::plotscope::workbench {
// 服务 id：产品/组合根在 startup 前把贡献登记进父容器；工作台从子容器按名取用。
constexpr nextpilot::plotscope::instantiation::ServiceIdentifier<IWorkbenchContributionsRegistry>
    kWorkbenchContributionsRegistryId{"workbench.contributions"};
} // namespace nextpilot::plotscope::workbench

namespace nextpilot::plotscope::workbench {

// 对位 VSCode `registerWorkbenchContribution2(id, ctor, phase)`：进程级登记面，
// 各 Workbench 组合根 的注册表在构造时复制这份清单。贡献实现随宿主编译/链接，
// 不需要产品入口逐个 include 或传回调。
void registerWorkbenchContribution2(
    const QString &id, const nextpilot::plotscope::instantiation::SyncDescriptor<IWorkbenchContribution> &descriptor,
    LifecyclePhase phase);

class WorkbenchContributionsRegistry final : public IWorkbenchContributionsRegistry
{
public:
    WorkbenchContributionsRegistry();
    ~WorkbenchContributionsRegistry() override;

    bool registerWorkbenchContribution(
        const QString &id,
        const nextpilot::plotscope::instantiation::SyncDescriptor<IWorkbenchContribution> &descriptor,
        LifecyclePhase phase) override;
    void instantiate(nextpilot::plotscope::instantiation::InstantiationService &services,
                     LifecyclePhase phase) override;

    // 按实例化逆序 dispose，并清空实例表；供组合根在 Workbench 销毁前显式调用。
    void disposeAll();

    int instantiatedCount() const { return static_cast<int>(m_instances.size()); }
    QStringList diagnostics() const { return m_diagnostics; }

private:
    struct Entry
    {
        QString id;
        std::shared_ptr<const nextpilot::plotscope::instantiation::IDescriptor> descriptor;
        LifecyclePhase phase = LifecyclePhase::Starting;
        bool instantiated = false;
    };

    std::vector<Entry> m_entries;
    std::vector<std::unique_ptr<IWorkbenchContribution>> m_instances;
    QStringList m_diagnostics;
};

// 对位 VSCode `export const WorkbenchContributionsRegistry`：模块级单例，不是服务。
// 对位基准 `WorkbenchContributionsRegistry.INSTANCE`（进程级单例）。
WorkbenchContributionsRegistry &workbenchContributionsRegistry();

} // namespace nextpilot::plotscope::workbench
