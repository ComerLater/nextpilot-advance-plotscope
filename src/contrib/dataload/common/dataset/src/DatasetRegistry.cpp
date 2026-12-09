#include "contrib/common/result.h"
#include "DatasetRegistry.h"
#include "ErrorCodes.h"

#include <algorithm>

namespace nextpilot::plotscope::dataset {
using nextpilot::plotscope::foundation::fail;
using nextpilot::plotscope::foundation::Result;
namespace err = nextpilot::plotscope::foundation::err;

DatasetRegistry::DatasetRegistry(QObject *parent) : QObject(parent) {}

DatasetId DatasetRegistry::add(Dataset dataset)
{
    const DatasetId id = m_nextId++;
    m_table.insert(id, std::move(dataset));
    Q_EMIT objectAdded(QVariant::fromValue(id)); // 统一节点信号（带 key）
    Q_EMIT datasetAdded(id);
    return id;
}

Result<DatasetId> DatasetRegistry::addWithId(Dataset dataset, const QString &requestedName)
{
    if (requestedName.isEmpty())
        return fail(err::Name, QStringLiteral("数据集名为空"));
    if (!dataset.name().isEmpty() && dataset.name() != requestedName)
        dataset = Dataset(requestedName);
    return add(std::move(dataset));
}

Result<DatasetId> DatasetRegistry::addWithStableId(Dataset dataset, DatasetId id)
{
    if (m_table.contains(id))
        return fail(err::DupId, QStringLiteral("数据集 id 已存在: %1").arg(id));
    m_table.insert(id, std::move(dataset));
    if (id >= m_nextId)
        m_nextId = id + 1; // 同步推进游标，防止后续自增撞车
    Q_EMIT objectAdded(QVariant::fromValue(id));
    Q_EMIT datasetAdded(id);
    return id;
}

bool DatasetRegistry::remove(DatasetId id)
{
    if (m_table.remove(id) == 0)
        return false;
    Q_EMIT objectRemoved(QVariant::fromValue(id));
    Q_EMIT datasetRemoved(id);
    return true;
}

DatasetId DatasetRegistry::findByContentSha256(const QString &sha256, const QString &parserId) const
{
    if (sha256.isEmpty())
        return kInvalidDataset;
    for (DatasetId id : ids())
    {
        const Dataset *ds = get(id);
        if (!ds || ds->contentSha256().isEmpty() || ds->contentSha256() != sha256)
            continue;
        if (!parserId.isEmpty() && ds->format() != parserId)
            continue;
        return id;
    }
    return kInvalidDataset;
}

const Dataset *DatasetRegistry::get(DatasetId id) const
{
    auto it = m_table.constFind(id);
    return it == m_table.constEnd() ? nullptr : &it.value();
}

Dataset *DatasetRegistry::getMutable(DatasetId id)
{
    auto it = m_table.find(id);
    return it == m_table.end() ? nullptr : &it.value();
}

QVector<DatasetId> DatasetRegistry::ids() const
{
    QVector<DatasetId> result;
    for (DatasetId id : m_table.keys())
        result.append(id);
    std::sort(result.begin(), result.end());
    return result;
}

QStringList DatasetRegistry::keysAsStrings() const
{
    QStringList out;
    for (DatasetId id : m_table.keys())
        out.append(QString::number(id));
    return out;
}

void DatasetRegistry::clear()
{
    const QList<DatasetId> all = m_table.keys(); // key 序（QMap 口径）
    m_table.clear();
    for (DatasetId id : all)
    {
        Q_EMIT objectRemoved(QVariant::fromValue(id));
        Q_EMIT datasetRemoved(id);
    }
}

} // namespace nextpilot::plotscope::dataset
