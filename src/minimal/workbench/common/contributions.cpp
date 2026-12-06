#include "contributions.h"

#include "base/common/lifecycle.h"

#include <QJsonArray>
#include <QJsonValue>
#include <QSet>

#include <QDebug>
#include <QString>

namespace nextpilot::plotscope::workbench {

namespace {

struct WorkbenchContribution2
{
    QString id;
    WorkbenchContributionCtor ctor;
    WorkbenchPhase phase = WorkbenchPhase::BlockStartup;
};

std::vector<WorkbenchContribution2> &registeredWorkbenchContributions2()
{
    // 函数内静态：跨 TU 的静态登记在动态初始化阶段写入这里，避免初始化顺序问题。
    static std::vector<WorkbenchContribution2> entries;
    return entries;
}

} // namespace

void registerWorkbenchContribution2(const QString &id, WorkbenchContributionCtor ctor, WorkbenchPhase phase)
{
    registeredWorkbenchContributions2().push_back(WorkbenchContribution2{id, std::move(ctor), phase});
}

QList<WorkbenchContributionInfo> registeredWorkbenchContributions()
{
    QList<WorkbenchContributionInfo> out;
    for (const WorkbenchContribution2 &entry : registeredWorkbenchContributions2())
        out.append(WorkbenchContributionInfo{entry.id, entry.phase});
    return out;
}

ContributionDiagnostic buildContributionDiagnostic()
{
    ContributionDiagnostic out;
    // 壳身份的 contribution id 白名单（变量名沿用历史 kShellOwners，实际按 entry.id 判定）：
    // 不用 core.* 前缀一刀切（业务贡献 core.plot/protocol/scripting 也用 core.*）。
    static const QSet<QString> kShellOwners{QStringLiteral("app.skeleton"), QStringLiteral("core.workbench"),
                                            QStringLiteral("core.workbench.files"), QStringLiteral("core.settings"),
                                            QStringLiteral("core.workbench.shell")};

    for (const WorkbenchContribution2 &entry : registeredWorkbenchContributions2())
    {
        out.lines << QStringLiteral("workbenchContribution %1 phase=%2")
                         .arg(entry.id, QString::number(static_cast<int>(toLifecyclePhase(entry.phase))));
        if (!kShellOwners.contains(entry.id))
            ++out.businessOwners;
    }
    return out;
}

WorkbenchContributionsRegistry::WorkbenchContributionsRegistry()
{
    // 每个工作台实例拿同一份进程级清单；重复 id 仍由 registerWorkbenchContribution 拒绝。
    for (const WorkbenchContribution2 &entry : registeredWorkbenchContributions2())
        registerWorkbenchContribution(entry.id, entry.ctor, entry.phase);
}

WorkbenchContributionsRegistry::~WorkbenchContributionsRegistry() { disposeAll(); }

void WorkbenchContributionsRegistry::disposeAll()
{
    // 对位基准 `instanceDisposables`：仅实例实现 IDisposable（`isDisposable`）才回收。
    // 逆序 dispose（与激活相反），先 dispose 再析构。
    for (auto it = m_instances.rbegin(); it != m_instances.rend(); ++it)
        if (*it)
        {
            auto *disposable = dynamic_cast<nextpilot::plotscope::base::IDisposable *>(it->get());
            if (!disposable)
                continue;
            try
            {
                disposable->dispose();
            }
            catch (...)
            {
                qWarning() << "[WorkbenchContributionsRegistry] dispose threw";
            }
        }
    m_instances.clear();
    // 对位基准 dispose 后 `instancesById` 清空：下一个工作台可重新 start 同一批贡献。
    for (Entry &entry : m_entries)
        entry.instantiated = false;
}

bool WorkbenchContributionsRegistry::registerWorkbenchContribution(const QString &id, WorkbenchContributionCtor ctor,
                                                                   WorkbenchPhase phase)
{
    // VSCode 以 id 区分贡献；同 id 重复登记会让 initialize 跑两遍（provider/命令双份），
    // 这里先到先得，后到直接拒绝并留下诊断。
    if (id.isEmpty())
    {
        m_diagnostics.append(
            QStringLiteral("contribution id is empty (phase=%1)").arg(static_cast<int>(toLifecyclePhase(phase))));
        return false;
    }
    for (const Entry &existing : m_entries)
    {
        if (existing.id == id)
        {
            m_diagnostics.append(QStringLiteral("duplicate contribution id %1 (phase=%2)")
                                     .arg(id)
                                     .arg(static_cast<int>(toLifecyclePhase(phase))));
            return false;
        }
    }

    Entry entry;
    entry.id = id;
    entry.ctor = std::move(ctor);
    entry.phase = phase;
    m_entries.push_back(std::move(entry));
    return true;
}

void WorkbenchContributionsRegistry::instantiate(nextpilot::plotscope::instantiation::InstantiationService &services,
                                                 LifecyclePhase phase)
{
    // 对位基准 `safeCreateContribution`：`instantiationService.createInstance(ctor)` 一步
    // 完成构造 + 依赖注入（本仓 createRaw(accessor) 的工厂内取服务并构造），没有 initialize
    // 后置钩子；构造成功后若实例 isDisposable 则由 disposeAll 回收。按索引遍历：工厂内
    // 追加登记时 vector 可能扩容，引用会失效。
    for (std::size_t i = 0; i < m_entries.size(); ++i)
    {
        if (m_entries[i].instantiated || toLifecyclePhase(m_entries[i].phase) != phase)
            continue;

        m_entries[i].instantiated = true;
        IWorkbenchContribution *contribution = nullptr;
        try
        {
            contribution = m_entries[i].ctor ? m_entries[i].ctor(services.accessor()) : nullptr;
        }
        catch (...)
        {
            m_diagnostics.append(QStringLiteral("contribution %1 factory threw (phase=%2)")
                                     .arg(m_entries[i].id)
                                     .arg(static_cast<int>(phase)));
            continue;
        }
        if (!contribution)
        {
            m_diagnostics.append(QStringLiteral("contribution %1 factory returned null (phase=%2)")
                                     .arg(m_entries[i].id)
                                     .arg(static_cast<int>(phase)));
            continue;
        }
        m_instances.emplace_back(contribution);
    }
}

WorkbenchContributionsRegistry &workbenchContributionsRegistry()
{
    static WorkbenchContributionsRegistry instance;
    return instance;
}

} // namespace nextpilot::plotscope::workbench
