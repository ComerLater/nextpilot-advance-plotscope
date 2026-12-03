#include "platform/theme/common/iconRegistry.h"

namespace nextpilot::plotscope::workbench {
namespace {

// 对位基准 iconRegistry.ts:302-311：模块级单例 + free function 注册入口。
// 本仓以 instance() 暴露单例；订阅句柄封装为 IDisposable（Qt 形态的 Disposable）。

class SubscriptionHandle final : public base::IDisposable
{
public:
    SubscriptionHandle(std::size_t key, std::function<void(std::size_t)> onDispose)
        : m_key(key), m_onDispose(std::move(onDispose))
    {
    }

    void dispose() override
    {
        if (!m_onDispose)
            return;
        auto fn = std::move(m_onDispose);
        m_onDispose = nullptr;
        fn(m_key);
    }

private:
    std::size_t m_key;
    std::function<void(std::size_t)> m_onDispose;
};

} // namespace

IconRegistry &IconRegistry::instance()
{
    static IconRegistry s_instance; // NOLINT
    return s_instance;
}

void IconRegistry::fireDidChange()
{
    // 复制一份再回调，避免 listener 在回调内 dispose 自身导致迭代中容器变更。
    std::vector<std::function<void()>> snapshot;
    snapshot.reserve(m_listeners.size());
    for (const auto &entry : m_listeners)
        snapshot.push_back(entry.second);
    for (const auto &listener : snapshot)
        listener();
}

ThemeIcon IconRegistry::registerIcon(const QString &id, const QIcon &defaults, const QString &description)
{
    // 对位基准 iconRegistry.ts:191-220：空 id / 空 defaults 拒绝；已存在则先到者为准，
    // 仅补 description 并 fire；不存在则新建并 fire，返回 { id }。
    if (id.isEmpty() || defaults.isNull())
        return ThemeIcon{};
    auto it = m_icons.find(id);
    if (it != m_icons.end())
    {
        if (!description.isEmpty() && !it->description.has_value())
        {
            it->description = description;
            fireDidChange();
        }
        return ThemeIcon{id};
    }
    IconContribution contribution;
    contribution.id = id;
    contribution.defaults = defaults;
    if (!description.isEmpty())
        contribution.description = description;
    m_icons.insert(id, contribution);
    fireDidChange();
    return ThemeIcon{id};
}

void IconRegistry::deregisterIcon(const QString &id)
{
    // 对位基准 iconRegistry.ts:223-232：删除并 fire。
    if (m_icons.remove(id) > 0)
        fireDidChange();
}

QList<IconContribution> IconRegistry::getIcons() const
{
    // 对位基准 iconRegistry.ts:234-236：返回所有 contribution 的快照。
    QList<IconContribution> result;
    result.reserve(m_icons.size());
    for (const auto &entry : m_icons)
        result.append(entry);
    return result;
}

std::optional<IconContribution> IconRegistry::getIcon(const QString &id) const
{
    // 对位基准 iconRegistry.ts:238-240：命中返回值，未命中返回 undefined。
    const auto it = m_icons.constFind(id);
    if (it == m_icons.constEnd())
        return std::nullopt;
    return it.value();
}

std::unique_ptr<base::IDisposable> IconRegistry::onDidChange(std::function<void()> listener)
{
    // 对位基准 iconRegistry.ts:96/162/328：Event<void> 订阅 + 返回 IDisposable 撤销句柄。
    const std::size_t key = m_nextListenerId++;
    m_listeners.emplace_back(key, std::move(listener));
    return std::make_unique<SubscriptionHandle>(key, [this](std::size_t k) {
        for (auto it = m_listeners.begin(); it != m_listeners.end(); ++it)
        {
            if (it->first == k)
            {
                m_listeners.erase(it);
                return;
            }
        }
    });
}

} // namespace nextpilot::plotscope::workbench
