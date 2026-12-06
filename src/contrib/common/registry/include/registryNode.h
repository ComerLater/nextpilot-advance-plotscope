#pragma once

// 注册节点基类：树的"门牌"。
//
// 范式：借鉴 RT-Thread rt_object —— 注册不是某个管理器的功能，是对象自带的属性。
// 继承 RegistryNode 即自动上树（构造 attach / 析构摘除），全体节点挂一棵 RegistryTree，
// (id, area) 即 rt_object 的 (type, name) 二元组——id 给机判，name 给人看，area 区分同类多表。
//
// 分工（节点不嵌表）：
//   RegistryNode                门牌：身份 + 可观测 + 取条目出口。**不含任何表成员**。
//   OrderedTable<T,Key>         存储：保序/拒重名/冻结，业务类自己持有。
//   业务类（如 SourceRegistry）  继承本类 + 内含表 + 三行转发（count/keysAsStrings/getRaw）。
//
// id 是**字符串**（不是封闭枚举）：各表在自己的头文件里声明常量
//   inline constexpr char kSourceRegistryId[] = "source";
// 于是"新增一张表"只新增一个文件，不改任何核心代码（VSCode 扩展点 id 同为字符串常量）。

#include "entryBase.h"
#include "orderedTable.h"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariant>

#include <typeinfo>

namespace nextpilot::plotscope::workbench {

class RegistryTree;

// 默认 area（对位 IntelliJ ExtensionPoint 的 area 缺省值）：find(id) 即 find(id, kDefaultArea)。
inline constexpr char kDefaultRegistryArea[] = "builtin";

// 注册节点基类【范式拍板】：继承即自动注册/卸载，全体节点挂一棵树。
// 树是 contrib 层公共设施（registryTree()，进程一份、只读出口），不由业务包
// 或组合根逐节点传入；无 VSCode 对位，例外登记见 vscode-alignment.md §3。
class RegistryNode : public QObject
{
    Q_OBJECT
public:
    // 身份构造时定死；构造即上树（挂到 contrib 层唯一的 registryTree()）。
    //   id   : 机器判别的表身份（字符串，各表常量自持）
    //   name : 人看的显示名（diag 输出用）
    //   area : 归属区（对位 IntelliJ ExtensionPoint area）——同一 id 在多个 area 各可有一张表
    //          （内置 + 各扩展包），(id, area) 在树上唯一。缺省 builtin。
    // 树不进构造参数：注册中心是 contrib 层公共设施，不该由某个业务包转手传入。
    explicit RegistryNode(const QString &id, const QString &name,
                          const QString &area = QString::fromLatin1(kDefaultRegistryArea), QObject *parent = nullptr);
    // 析构自动从树摘除（树先亡时 RegistryTree 析构会摘走本指针，见 RegistryTree）。
    ~RegistryNode() override;

    // ---- 身份（非虚）----
    QString id() const { return m_id; }
    QString name() const { return m_name; }
    QString area() const { return m_area; }

    // ---- 可观测（子类实现；值条目经节点间接可枚举，不上树）----
    virtual int count() const = 0;
    virtual QStringList keysAsStrings() const = 0;

    // ---- 统一取条目出口 ----
    // 从树上拿到本节点后，一步取到条目：tree.find(kSourceRegistryId)->get<DataSourceInfo>("3")
    // 类型不符返回 nullptr（dynamic_cast 兜底），不做静态转型。
    template <typename T> const T *get(const QString &key) const
    {
        const EntryBase *raw = getRaw(key);
        return raw ? dynamic_cast<const T *>(raw) : nullptr;
    }

Q_SIGNALS:
    // 统一信号【拍板：带 key】——消费方可精准响应"某条"（画布联动铺路）。
    // 各子类旧具名信号（datasetAdded 等）保留，与基类信号并存（测试零改动）。
    void objectAdded(QVariant key);
    void objectRemoved(QVariant key);

protected:
    friend class RegistryTree;

    // 子类实现：按 id 取条目（key 怎么转由子类知道）。返回静态转型后的基类指针。
    virtual const EntryBase *getRaw(const QString &key) const = 0;

    QString m_id;
    QString m_name;
    QString m_area;
    RegistryTree *m_tree = nullptr; // 反向指针：析构自动摘除用；树先亡时被清空
};

} // namespace nextpilot::plotscope::workbench
