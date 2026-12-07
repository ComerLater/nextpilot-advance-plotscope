#pragma once

// 数据集注册表（ps_dataset 包里）：登记「已就绪、可被消费的数据集」，只认 IDataset 契约。
//
// 为什么随包走而不留在 common：
//   common 只留契约（DatasetContract.h 的 IDataset）与机制（RegistryNode/OrderedTable），
//   这是消费方共读的那张脸；登记表本身属于"造数据"的那一半能力，跟 Dataset 实现放在
//   contrib/dataset/model，包才是一个完整的数据读写单元。消费方要查表就链 ps_dataset——
//   它只带 Qt Core/Gui + Rust kernel，不带 Widgets，绘图页与 CLI 都不会被界面拖下水。
//
// 形态：OrderedTable<shared_ptr<IDataset>, DatasetId>——表持所有权，对外发强引用副本：
//   - 消费方拿到的 shared_ptr 保证取到的那一刻对象还活着（并发注销不悬垂）；
//   - id 只由中枢分配、永不复用；移除时广播 datasetRemoved，消费方据此丢弃缓存，
//     不会把"旧 id 的新数据"当成同一份（防 ABA）；
//   - 表的条目类型是契约，不是 Dataset——机制层不认识 kernel 结构。
//
// 归属：本表不知道自己被谁登记、被谁消费，也不知道数据来自 ulg/csv/udp。

#include "contrib/common/result.h"
#include "DatasetContract.h"
#include "RegistryNode.h"

#include <QObject>
#include <QStringList>
#include <QVector>

#include <memory>
#include <type_traits>

namespace nextpilot::plotscope::dataset {

using nextpilot::plotscope::foundation::Result;

// 本表在树上的身份（id 字符串，新增表只加自己的常量）。
inline constexpr char kDatasetRegistryId[] = "dataset";

class DatasetRegistry : public nextpilot::plotscope::workbench::RegistryNode
{
    Q_OBJECT
public:
    // 统一取条目出口：基类模板 get<T> 与下面的强类型 get() 并存，必须显式引入。
    using nextpilot::plotscope::workbench::RegistryNode::get;

    // 构造即上树（不存在不上树形态）。
    explicit DatasetRegistry(QObject *parent = nullptr);

    // ---- 登记面 ----
    // 收契约句柄，表持所有权（登记一次，N 处消费）。
    DatasetId add(std::shared_ptr<IDataset> dataset);

    // 具体实现（如 Dataset 门面默认实现之外的自定义后端）按值登记：
    // 句柄本身很便宜（内部共享指针），这里只做一次 make_shared 包装。
    template <class T, std::enable_if_t<std::is_base_of_v<IDataset, T>, int> = 0> DatasetId add(T dataset)
    {
        return add(std::make_shared<T>(std::move(dataset)));
    }

    // 以指定名字登记：名字由登记方给（管道是 "src<源id>_<解析器id>"），空名拒收。
    Result<DatasetId> addWithId(std::shared_ptr<IDataset> dataset, const QString &requestedName);

    template <class T, std::enable_if_t<std::is_base_of_v<IDataset, T>, int> = 0>
    Result<DatasetId> addWithId(T dataset, const QString &requestedName)
    {
        return addWithId(std::make_shared<T>(std::move(dataset)), requestedName);
    }

    // 以显式稳定 id 登记：录制/回放时意图携带同一个 id，避免会话内自增 id 漂移。
    // 若 id 已被占用则失败。会同步推进自增游标防止后续自增冲突。
    Result<DatasetId> addWithStableId(std::shared_ptr<IDataset> dataset, DatasetId id);

    template <class T, std::enable_if_t<std::is_base_of_v<IDataset, T>, int> = 0>
    Result<DatasetId> addWithStableId(T dataset, DatasetId id)
    {
        return addWithStableId(std::make_shared<T>(std::move(dataset)), id);
    }

    bool remove(DatasetId id);

    // ---- 消费面 ----
    // 发强引用副本：即便随后被注销，消费方手里的对象仍有效；判空直接看指针。
    std::shared_ptr<IDataset> get(DatasetId id) const;
    // 升序（表内是插入序，工作台保留旧排序口径）。
    QVector<DatasetId> ids() const;

    int count() const override { return m_table.count(); }
    QStringList keysAsStrings() const override;

    void clear();

Q_SIGNALS:
    void datasetAdded(DatasetId id);
    void datasetRemoved(DatasetId id);

protected:
    // 树上的统一取条目出口（EntryBase 由契约的 entryBase() 给出）。
    const nextpilot::plotscope::workbench::EntryBase *getRaw(const QString &key) const override;

private:
    nextpilot::plotscope::workbench::OrderedTable<std::shared_ptr<IDataset>, DatasetId> m_table;
    DatasetId m_nextId = 0; // 自增游标（整型 Key 专用）
};

} // namespace nextpilot::plotscope::dataset
