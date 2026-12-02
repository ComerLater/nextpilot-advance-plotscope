#include "InstantiationService.h"

#include <QVector>
#include <algorithm>

namespace nextpilot::plotscope::instantiation {

InstantiationService::InstantiationService(InstantiationService *parent) : m_parent(parent) {}

InstantiationService::InstantiationService(const ServiceCollection &services)
{
    // 对位基准 constructor：只把 collection 存进自身并登记 `IInstantiationService`，
    // 不建任何实例；实例由 `_getOrCreateServiceInstance` 在首次取用时创建并缓存。
    Entry self;
    self.instance = this;
    self.owner = QStringLiteral("instantiation");
    self.typeTag = ServiceTypeTag<IInstantiationService>::value();
    self.seq = ++m_seq;
    m_entries.insert(kInstantiationServiceId.name(), self);

    for (auto it = services.entries().cbegin(); it != services.entries().cend(); ++it)
    {
        Entry e;
        e.owner = QStringLiteral("singleton");
        e.typeTag = it.value().typeTag;
        e.seq = ++m_seq;
        e.descriptor = it.value().descriptor;
        e.instance = it.value().instance;
        m_entries.insert(it.key(), e);
    }
}

std::unique_ptr<IInstantiationService> InstantiationService::createChild(const ServiceCollection &services)
{
    // 对位基准 createChild：只建子容器并挂父，不提前建实例。
    auto child = std::make_unique<InstantiationService>(this);
    for (auto it = services.entries().cbegin(); it != services.entries().cend(); ++it)
    {
        Entry e;
        e.owner = QStringLiteral("child");
        e.version = 1;
        e.typeTag = it.value().typeTag;
        e.seq = ++child->m_seq;
        e.descriptor = it.value().descriptor;
        e.instance = it.value().instance;
        child->m_entries.insert(it.key(), e);
    }
    return child;
}

InstantiationService::Entry *InstantiationService::findEntryForRead(const QString &id) const
{
    auto it = m_entries.find(id);
    if (it == m_entries.end())
        return m_parent ? m_parent->findEntryForRead(id) : nullptr;

    Entry *e = &it.value();
    if (!e->instance && e->descriptor)
    {
        // 对位 `_safeCreateAndCacheServiceInstance`：同 id 递归取用直接拒绝，防依赖成环。
        if (m_activeInstantiations.contains(id))
        {
            appendDiagnostic(QStringLiteral("accessor: recursive instantiation of '%1'").arg(id));
            return nullptr;
        }
        m_activeInstantiations.insert(id);
        e->instance = e->descriptor->createRaw(accessor());
        m_activeInstantiations.remove(id);
        e->ownsInstance = e->instance != nullptr;
        if (!e->instance)
            appendDiagnostic(QStringLiteral("accessor: descriptor produced null (id=%1)").arg(id));
    }
    return e;
}

QStringList InstantiationService::ids() const
{
    QStringList out = m_entries.keys();
    if (m_parent)
        out.append(m_parent->ids());
    out.removeDuplicates();
    out.sort();
    return out;
}

QStringList InstantiationService::idsByOwner(const QString &owner) const
{
    QStringList out;
    for (auto it = m_entries.cbegin(); it != m_entries.cend(); ++it)
        if (it.value().owner == owner)
            out.append(it.key());
    out.sort();
    return out;
}

QStringList InstantiationService::diagnostics() const { return m_diagnostics; }

void InstantiationService::releaseOwned(Entry &entry) const
{
    if (entry.ownsInstance && entry.descriptor && entry.instance)
        entry.descriptor->destroyRaw(entry.instance);
    entry.ownsInstance = false;
    entry.instance = nullptr;
}

void InstantiationService::appendDiagnostic(const QString &msg) const { m_diagnostics.append(msg); }

void InstantiationService::clear()
{
    for (auto it = m_entries.begin(); it != m_entries.end(); ++it)
        releaseOwned(it.value());
    m_entries.clear();
    m_diagnostics.clear();
    m_removedLog.clear();
    m_seq = 0;
}

} // namespace nextpilot::plotscope::instantiation
