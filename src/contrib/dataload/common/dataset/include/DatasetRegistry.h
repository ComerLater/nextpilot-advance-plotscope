#pragma once

#include "contrib/common/result.h"
#include "Dataset.h"
#include "base/common/errors.h"

#include <QMap>
#include <QObject>
#include <QVariant>
#include <QVector>

namespace nextpilot::plotscope::dataset {

using nextpilot::plotscope::foundation::Result;

// 本表的身份常量（诊断/日志用；不再作为全局注册树上的门牌）。
inline constexpr char kDatasetRegistryId[] = "dataset";

// Dataset 的唯一所有者。模块与扩展都不拥有数据，只通过 IDataService 访问。
// 模块卸载时数据不受影响——这是"装卸不牵连"的根本保证。
//
// 形态：纯 QObject + 自有 QMap<DatasetId, Dataset>。旧机制曾让它继承
// RegistryNode 挂到进程级注册树（构造即上树、全局可查）——已退役：模块之间
// 不通过全局树互相认识，改由数据领域服务契约显式传递。本表只保留领域 CRUD
// 与强类型信号；条目经强类型 get(id) 取用。
class DatasetRegistry : public QObject
{
    Q_OBJECT
public:
    explicit DatasetRegistry(QObject *parent = nullptr);

    DatasetId add(Dataset dataset);
    Result<DatasetId> addWithId(Dataset dataset, const QString &requestedName);

    // 以显式稳定 id 存入：录制/回放时意图携带同一个 id，避免会话内自增 id 漂移。
    // 若 id 已被占用则失败。会同步推进自增游标防止后续自增冲突。
    Result<DatasetId> addWithStableId(Dataset dataset, DatasetId id);

    // 内容寻址去重：按 (内容指纹, 解析器 id) 找已入仓的数据集，未命中返回 kInvalidDataset。
    // 身份与句柄分离：DatasetId 仍是会话内 int 句柄，内容指纹才是跨会话身份。
    // 相同字节内容（哪怕换了文件名/路径）+ 同一解析器 → 命中同一个 id，避免"换文件又是一个 id"。
    // 必须带 parserId：同一份字节用不同解析器会产出不同数据集，不能只按内容复用。
    // parserId 留空则只按内容指纹匹配（调用方需自担多解析器串味风险）。
    DatasetId findByContentSha256(const QString &sha256, const QString &parserId = QString()) const;

    bool remove(DatasetId id);
    const Dataset *get(DatasetId id) const;
    // 可变访问：仅限宿主级"数据集维护"操作——增量派生刷新前的 refreshSchema、
    // 录制回放的 appendFrame 等（Dataset 是共享句柄，可变方法作用于 kernel 本体）。
    Dataset *getMutable(DatasetId id);
    // 升序（表内是插入序，本工作台保留旧排序口径，测试零改动）。
    QVector<DatasetId> ids() const;

    int count() const { return m_table.count(); }
    QStringList keysAsStrings() const;

    void clear();

Q_SIGNALS:
    void datasetAdded(DatasetId id);
    void datasetRemoved(DatasetId id);
    // 统一节点信号（诊断可观测）：增删各发一条，带 key。
    void objectAdded(QVariant key);
    void objectRemoved(QVariant key);

private:
    QMap<DatasetId, Dataset> m_table;
    DatasetId m_nextId = 0; // 自增游标（整型 Key 专用）
};

} // namespace nextpilot::plotscope::dataset
