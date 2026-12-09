#include "DerivedSeriesStore.h"

namespace nextpilot::plotscope::context {

DerivedSeriesStore::DerivedSeriesStore(QObject *parent) : QObject(parent) {}

QString DerivedSeriesStore::registerSeries(const Entry &entry)
{
    auto it = m_entries.find(entry.name);
    const bool replacing = it != m_entries.end();
    if (replacing)
        it.value() = entry; // 同名覆盖 = 刷新缓存（key 位置不动）
    else
        m_entries.insert(entry.name, entry);
    if (!replacing)
        Q_EMIT objectAdded(entry.name); // M2.8：统一节点信号（带 key）
    Q_EMIT changed();
    return entry.name;
}

const DerivedSeriesStore::Entry *DerivedSeriesStore::get(const QString &name) const
{
    auto it = m_entries.constFind(name);
    return it == m_entries.constEnd() ? nullptr : &it.value();
}

bool DerivedSeriesStore::appendSeries(const QString &name, const QVector<double> &tNew, const QVector<double> &vNew,
                                      qint64 waterUs)
{
    auto it = m_entries.find(name);
    if (it == m_entries.end())
        return false;
    Entry *e = &it.value();
    e->t += tNew;
    e->v += vNew;
    e->waterUs = waterUs;
    Q_EMIT changed();
    return true;
}

bool DerivedSeriesStore::remove(const QString &name)
{
    if (m_entries.remove(name) == 0)
        return false;
    Q_EMIT objectRemoved(name); // M2.8：统一节点信号（带 key）
    Q_EMIT changed();
    return true;
}

int DerivedSeriesStore::removeAllForDataset(int datasetId)
{
    int removed = 0;
    const auto entries = m_entries.values();
    for (const Entry &e : entries)
    {
        if (e.datasetId == datasetId && m_entries.remove(e.name))
        {
            Q_EMIT objectRemoved(e.name); // M2.8：统一节点信号（带 key）
            ++removed;
        }
    }
    if (removed > 0)
        Q_EMIT changed();
    return removed;
}

QStringList DerivedSeriesStore::names() const { return m_entries.keys(); }

QVector<DerivedSeriesStore::Entry> DerivedSeriesStore::all() const
{
    const auto vals = m_entries.values();
    return QVector<Entry>(vals.cbegin(), vals.cend());
}

} // namespace nextpilot::plotscope::context
