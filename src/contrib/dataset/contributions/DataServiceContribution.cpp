#include "DataServiceContribution.h"

#include "DataService.h"

#include <QVector>

#include <memory>

namespace nextpilot::plotscope::contrib::data {

using nextpilot::plotscope::data::DataService;
using nextpilot::plotscope::data::dataService;
using nextpilot::plotscope::data::setDataService;

namespace {

// 存活贡献持有中枢的栈：后构造者持有全局访问器，销毁时回退到上一个存活者。
QVector<DataService *> &ownerStack()
{
    static QVector<DataService *> stack;
    return stack;
}

} // namespace

DataServiceContribution::DataServiceContribution(const instantiation::ServicesAccessor &)
{
    m_registered = true;
    m_serviceOwner = std::make_unique<DataService>();
    ownerStack().append(m_serviceOwner.get());
    setDataService(m_serviceOwner.get());
}

DataServiceContribution::~DataServiceContribution() { unregister(); }

void DataServiceContribution::dispose() { unregister(); }

void DataServiceContribution::unregister()
{
    if (!m_registered)
        return;
    // 从存活栈移除自己，全局回退到上一个存活者；先销毁者不得把别人的中枢置空，
    // 后销毁者也不得让仍存活的早期实例失去访问器。
    auto &stack = ownerStack();
    stack.removeAll(m_serviceOwner.get());
    if (dataService() == m_serviceOwner.get())
        setDataService(stack.isEmpty() ? nullptr : stack.last());
    m_serviceOwner.reset();
    m_registered = false;
}

} // namespace nextpilot::plotscope::contrib::data

namespace {

// 静态自注册 TU：对位 VSCode 模块副作用导入。构造函数 noexcept + factory 用
// make_unique(...).release()——满足 LLVM 23 两条静态初始化检查。
struct DataServiceContributionRegistrar
{
    DataServiceContributionRegistrar() noexcept
    {
        using namespace nextpilot::plotscope;
        workbench::registerWorkbenchContribution2(
            QStringLiteral("core.data.service"),
            [](const instantiation::ServicesAccessor &a) {
                return std::make_unique<contrib::data::DataServiceContribution>(a).release();
            },
            // 中枢必须在同组其它贡献（命令/状态栏，BlockRestore）之前就位。
            workbench::WorkbenchPhase::BlockStartup);
    }
};
[[maybe_unused]] const DataServiceContributionRegistrar g_dataServiceContributionRegistered;

} // namespace
