#pragma once

// 对位 VSCode platform/quickinput/common/quickAccess.ts：
// IQuickAccessProvider / IQuickAccessProviderDescriptor / IQuickAccessRegistry /
// QuickAccessRegistry / Extensions / DefaultQuickAccessFilterValue 集中于此。
// C++ 承载：TS 的 provider ctor 工厂用 LambdaQuickAccessProvider（闭包）适配，
// 属语言差异，不改契约名与机制语义。

#include "platform/quickinput/browser/commandsQuickAccess.h"

#include <functional>

namespace nextpilot::plotscope::workbench {

// 对位基准 quickAccess.ts:107 DefaultQuickAccessFilterValue。
enum class DefaultQuickAccessFilterValue
{
    PRESERVE = 0,
    LAST = 1
};

// 快速访问 provider（基准 quickAccess.ts:120 IQuickAccessProvider）。
// 同一面板按输入前缀分派数据源；C++ 侧把 provide() 收敛为按 query 产出候选，
// 打分排序仍由 CommandPalette 统一负责。
// 面板持 provider 裸指针，所有权归注册方（Workbench），不随面板析构。
class IQuickAccessProvider
{
public:
    virtual ~IQuickAccessProvider() = default;

    virtual QString prefix() const = 0;
    virtual QString placeholder() const = 0;
    virtual QList<CommandPalette::Item> provide(const QString &query) = 0;
};

// lambda 适配器（语言差异：TS 直接注册 ctor，C++ 用闭包具名化），
// 让工作台以闭包注册 default / > / : 三个 provider，不必各造一个子类。
class LambdaQuickAccessProvider final : public IQuickAccessProvider
{
public:
    LambdaQuickAccessProvider(QString prefix, QString placeholder,
                              std::function<QList<CommandPalette::Item>(const QString &)> provider)
        : m_prefix(std::move(prefix)), m_placeholder(std::move(placeholder)), m_provider(std::move(provider))
    {
    }

    QString prefix() const override { return m_prefix; }
    QString placeholder() const override { return m_placeholder; }
    QList<CommandPalette::Item> provide(const QString &query) override
    {
        return m_provider ? m_provider(query) : QList<CommandPalette::Item>();
    }

private:
    QString m_prefix;
    QString m_placeholder;
    std::function<QList<CommandPalette::Item>(const QString &)> m_provider;
};

} // namespace nextpilot::plotscope::workbench
