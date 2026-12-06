#pragma once

#include "contrib/common/result.h"
#include "Dataset.h"
#include "orderedTable.h"
#include "registryNode.h"
#include "base/common/errors.h"

#include <QObject>
#include <QVector>

namespace nextpilot::plotscope::dataset {

using nextpilot::plotscope::foundation::Result;
using nextpilot::plotscope::workbench::OrderedTable;
using nextpilot::plotscope::workbench::RegistryNode;

// 本表在树上的身份（id 字符串，新增表只加自己的常量）。
inline constexpr char kDatasetRegistryId[] = "dataset";

// Dataset 的唯一所有者。模块与扩展都不拥有数据，只通过 repo 访问。
// 模块卸载时数据不受影响——这是"装卸不牵连"的根本保证。
//
// 形态（节点不嵌表）：继承 RegistryNode 拿"树上的门牌"，表 OrderedTable<Dataset, DatasetId>
// 是自己的成员。节点负责身份/信号/取条目出口，表负责保序存储——职责分开，
// 通用存储算法只有一份（orderedTable.h）。
class DatasetRegistry : public RegistryNode
{
    Q_OBJECT
public:
    // 统一取条目出口：基类模板 get<T> 与下面的强类型 get() 并存，必须显式引入。
    using nextpilot::plotscope::workbench::RegistryNode::get;
    // 组合根/单测统一用：构造即上树（不存在不上树形态，M2.8 遗留2 收口拍板）。
    explicit DatasetRegistry(QObject *parent = nullptr);

    DatasetId add(Dataset dataset);
    Result<DatasetId> addWithId(Dataset dataset, const QString &requestedName);

    // 以显式稳定 id 存入：录制/回放时意图携带同一个 id，避免会话内自增 id 漂移。
    // 若 id 已被占用则失败。会同步推进自增游标防止后续自增冲突。
    Result<DatasetId> addWithStableId(Dataset dataset, DatasetId id);

    bool remove(DatasetId id);
    const Dataset *get(DatasetId id) const;
    // 可变访问：仅限宿主级"数据集维护"操作——增量派生刷新前的 refreshSchema、
    // 录制回放的 appendFrame 等（Dataset 是共享句柄，可变方法作用于 kernel 本体）。
    Dataset *getMutable(DatasetId id);
    // 升序（表内是插入序，本工作台保留旧排序口径，测试零改动）。
    QVector<DatasetId> ids() const;

    int count() const override { return m_table.count(); }
    QStringList keysAsStrings() const override;

    void clear();

Q_SIGNALS:
    void datasetAdded(DatasetId id);
    void datasetRemoved(DatasetId id);

protected:
    // 树上的统一取条目出口（唯一转型点，见 RegistryNode::get<T>）。
    const nextpilot::plotscope::workbench::EntryBase *getRaw(const QString &key) const override;

private:
    OrderedTable<Dataset, DatasetId> m_table;
    DatasetId m_nextId = 0; // 自增游标（整型 Key 专用）
};

} // namespace nextpilot::plotscope::dataset
