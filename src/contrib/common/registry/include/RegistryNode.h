#pragma once

// 注册机制（机制层）：注册节点 + 它用到的容器与条目基类，一个头落地。
//
// 范式：借鉴 RT-Thread rt_object —— 注册不是某个管理器的功能，是对象自带的属性。
// 继承 RegistryNode 即自动上树（构造 attach / 析构摘除），全体节点挂一棵 RegistryTree，
// (id, area) 即 rt_object 的 (type, name) 二元组——id 给机判，name 给人看，area 区分同类多表。
//
// 本文件四块，从下往上依赖（同一头，避免互相 include 成环）：
//   EntryBase                 条目基类：虚析构 + get<T>() 的 dynamic_cast 兜底
//   OrderedTable<T,Key>       存储：保序 / 拒重名 / 可冻结 / 登记凭据 + 归属。无身份、不上树
//   StaticTable<Entry,Key>    静态表门面：进程内一份、启动期填满、之后只读（全 static + 惰性表）
//   RegistryNode              树上的门牌：身份 + 可观测 + 取条目出口。**不含任何表成员**
//
// 分工：业务类（如 SourceRegistry）继承 RegistryNode + 内含 OrderedTable + 三行转发
// （count / keysAsStrings / getRaw）；静态表用 StaticTable 这层门面，不需要实例。
//
// 不依赖 Qt Widgets；只依赖 QtCore + base/common/lifecycle.h（IDisposable）。

#include "base/common/lifecycle.h"

#include <QHash>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariant>

#include <functional>
#include <memory>
#include <typeinfo>
#include <utility>

namespace nextpilot::plotscope::workbench {

// ==== EntryBase ====
// 条目基类：只为两件事——
//   1) 虚析构：条目类型不同，节点转型持有/释放时能安全；
//   2) RegistryNode::get<T>() 的 dynamic_cast 兜底（类型不符返回 nullptr，不读垃圾）。
//
// 不参与索引，不承担多态分发——多态会与解析器 SPI 的纯 C ABI 冲突，
// 这一类"能力/实例/产物"表只用它做转型基类，不做行为扩展。
class EntryBase
{
public:
    virtual ~EntryBase() = default;
};

// ==== OrderedTable ====
// 有序条目容器：id → 条目的增删查遍历。**只是容器**，没有身份、不上树。
//
// 保序语义：keys() 按**插入顺序**返回（非 hash 序）——登记顺序即展示顺序
// （如派生目录、数据集树）。改值用 find() 取指针改写，位置不动。
template <typename T, typename Key = QString> class OrderedTable
{
public:
    using value_type = T;
    using key_type = Key;

    // D10 启动期冻结：贡献点收集完成后调用，此后所有写操作被拒（先到者为准的顺序不再变）。
    // 默认不冻结——纯数据容器行为不变，只有显式 freeze() 的表才锁定。
    void freeze() { m_frozen = true; }
    bool isFrozen() const { return m_frozen; }

    // 登记条目；重复 id 或已冻结返回 false（先到者为准）。登记顺序被记录。
    bool insert(const Key &id, T entry) { return insert(id, std::move(entry), nullptr, QString()); }

    // 带凭据的登记（对位 VSCode CommandsRegistry.registerCommand 返回 IDisposable）：
    //   tokenOut   —— 带回本次登记的凭据，撤销时用它对齐"自己那一条"；
    //   provider   —— 登记者归属（"builtin" / "plugin:<文件名>"），供整批撤销与诊断。
    // 语义不变：重复 id 仍先到者为准（后到者返回 false，tokenOut 不被写入）。
    bool insert(const Key &id, T entry, quint64 *tokenOut, const QString &provider)
    {
        if (m_frozen || m_map.contains(id))
            return false;
        const quint64 token = m_nextToken++;
        m_map.insert(id, std::move(entry));
        m_tokens.insert(id, token);
        if (!provider.isEmpty())
            m_providers.insert(id, provider);
        m_order.append(id);
        if (tokenOut)
            *tokenOut = token;
        return true;
    }

    // 移除条目，返回是否存在并被移除；已冻结拒绝。
    bool remove(const Key &id)
    {
        if (m_frozen)
            return false;
        if (m_map.remove(id) == 0)
            return false;
        m_tokens.remove(id);
        m_providers.remove(id);
        m_order.removeOne(id);
        return true;
    }

    // 凭据对齐的撤销（对位 CommandsRegistry 的 removeFn）：token 与当前条目不符则不删，
    // 避免"我注册的条目已被别人替换后，我的撤销把别人的删掉"。
    bool remove(const Key &id, quint64 token)
    {
        if (m_frozen || tokenOf(id) != token || token == 0)
            return false;
        return remove(id);
    }

    // 本次登记的凭据；未登记返回 0。
    quint64 tokenOf(const Key &id) const { return m_tokens.value(id, 0); }

    // 登记者归属；未登记或未声明返回空串。
    QString providerOf(const Key &id) const { return m_providers.value(id); }

    // 某归属名下的全部 id，按登记顺序。
    QList<Key> keysOfProvider(const QString &provider) const
    {
        QList<Key> out;
        for (const Key &k : m_order)
            if (m_providers.value(k) == provider)
                out.append(k);
        return out;
    }

    // 整批撤销某归属的全部条目（模块卸载）；已冻结时一条都不动，返回 0。
    int removeByProvider(const QString &provider)
    {
        if (m_frozen || provider.isEmpty())
            return 0;
        const QList<Key> doomed = keysOfProvider(provider);
        int removed = 0;
        for (const Key &k : doomed)
            if (remove(k))
                ++removed;
        return removed;
    }

    // 查询条目；不存在返回 nullptr。指针在下次增删前有效（可变访问用于改值）。
    T *find(const Key &id) const
    {
        auto it = m_map.constFind(id);
        if (it == m_map.constEnd())
            return nullptr;
        return const_cast<T *>(&it.value());
    }

    // 取条目副本；不存在返回 defaultValue。指针型条目用它比 find() 顺手。
    T value(const Key &id, const T &defaultValue = T{}) const
    {
        auto it = m_map.constFind(id);
        return it == m_map.constEnd() ? defaultValue : it.value();
    }

    bool contains(const Key &id) const { return m_map.contains(id); }

    // 已登记 id 列表，**按插入顺序**。
    QList<Key> keys() const { return m_order; }

    // 已登记条目列表，按插入顺序。
    QList<T> values() const
    {
        QList<T> out;
        out.reserve(m_order.size());
        for (const Key &k : m_order)
            out.append(m_map.value(k));
        return out;
    }

    int count() const { return m_map.size(); }
    bool isEmpty() const { return m_map.isEmpty(); }
    void clear()
    {
        if (m_frozen)
            return;
        m_map.clear();
        m_tokens.clear();
        m_providers.clear();
        m_order.clear();
    }

private:
    QHash<Key, T> m_map;
    QHash<Key, quint64> m_tokens;    // 登记凭据（撤销对位用）
    QHash<Key, QString> m_providers; // 登记者归属（整批撤销用）
    QList<Key> m_order;              // 插入顺序（保序视图）
    bool m_frozen = false;
    quint64 m_nextToken = 1;
};

template <typename Entry, typename Key> struct AutoRegistrar;

// ==== StaticTable ====
// 静态表门面：给"进程内一份、启动期填满、之后只读"的表一个统一入口。
//   - 全 static：不需要实例、不需要注入；
//   - 惰性 Meyers 表（函数内 static）：免疫跨 TU 静态初始化顺序问题；
//   - insert 前置校验：空 id 拒收、Entry::valid() 拒收；重名先到者为准。
//
// 有运行时生命周期的表**不用这个**——那类表归组合根（RegistryNode + OrderedTable）持有。
//
// 注册面与命令注册表（minimal/platform/commands 的 CommandsRegistry）同构：
//   insert(...)           —— 一次性登记，返回 bool（编译期自注册 PS_AUTO_REGISTER 走这条）
//   registerEntry(...)    —— 返回 base::IDisposable：dispose 只摘自己那一条（带凭据对齐）
//   removeByProvider(...) —— 按归属整批撤销（模块卸载不用逐个记 id）
//   onDidRegister(...)    —— 新条目出现时通知消费者（命令面板式增量刷新，不轮询）
//   freeze()/isFrozen()   --- 启动期收集完成后锁定，此后写操作一律拒收
//
// 用法：新增一张静态表 = 定义 Entry（带 valid()）+ 一行 `using XxxTable = StaticTable<Entry>`；
// 有额外领域方法就继承它补（只补领域方法，不碰存储）。
template <typename Entry, typename Key = QString> class StaticTable
{
public:
    using EntryListener = std::function<void(const Key &id)>;

    // 登记一条。空 id / 无效条目拒收；重复 id 先到者为准。
    static bool insert(const Key &id, Entry entry)
    {
        if (id.isEmpty() || !entry.valid())
            return false;
        if (!table().insert(id, std::move(entry), nullptr, QString()))
            return false;
        notifyRegistered(id);
        return true;
    }

    // 带归属的登记（provider = "builtin" / "plugin:<文件名>"）：供 removeByProvider 整批撤销。
    static bool insert(const Key &id, Entry entry, const QString &provider)
    {
        if (id.isEmpty() || !entry.valid())
            return false;
        if (!table().insert(id, std::move(entry), nullptr, provider))
            return false;
        notifyRegistered(id);
        return true;
    }

    // 登记并返回撤销凭据（对位 CommandsRegistry.registerCommand 的 IDisposable）。
    // 重复 id / 空 id / 无效条目返回 nullptr（先到者为准，不覆盖既有条目）。
    static std::unique_ptr<base::IDisposable> registerEntry(const Key &id, Entry entry, const QString &provider = {})
    {
        if (id.isEmpty() || !entry.valid())
            return nullptr;
        quint64 token = 0;
        if (!table().insert(id, std::move(entry), &token, provider))
            return nullptr;
        notifyRegistered(id);
        // 撤销时按凭据对齐：条目已被别的登记者替换则不误删。
        return std::make_unique<base::LambdaDisposable>([id, token]() { table().remove(id, token); });
    }

    // 按归属整批撤销，返回撤销条数（已冻结时 0）。
    static int removeByProvider(const QString &provider) { return table().removeByProvider(provider); }

    // 归属查询：某 id 的登记者、某登记者名下的 id（登记顺序）、某 id 的登记凭据。
    static QString providerOf(const Key &id) { return table().providerOf(id); }
    static QList<Key> keysOfProvider(const QString &provider) { return table().keysOfProvider(provider); }
    static quint64 tokenOf(const Key &id) { return table().tokenOf(id); }

    // 新条目出现时回调（只在 insert/registerEntry 成功后触发；PS_AUTO_REGISTER 的启动期
    // 自注册不触发——那时 listener 还没挂上，也不该为它多走一次快照）。
    static std::unique_ptr<base::IDisposable> onDidRegister(EntryListener listener)
    {
        const int token = nextListenerToken();
        listeners().insert(token, std::move(listener));
        return std::make_unique<base::LambdaDisposable>([token]() { listeners().remove(token); });
    }

    // 启动期收集完成后锁定（对位 OrderedTable::freeze 的静态表出口）：此后 insert/
    // registerEntry/remove/removeByProvider 一律拒收，查询不受影响。
    static void freeze() { table().freeze(); }
    static bool isFrozen() { return table().isFrozen(); }

    static const Entry *find(const Key &id) { return table().find(id); }
    static bool remove(const Key &id) { return table().remove(id); }
    static QList<Key> keys() { return table().keys(); } // 登记顺序
    static int count() { return table().count(); }
    static void reset() { table().clear(); } // 仅测试用：同进程重复装配

private:
    // 函数局部 static：表保证先于一切登记者构造。命名避开守卫禁用的 instance()。
    static OrderedTable<Entry, Key> &table()
    {
        static OrderedTable<Entry, Key> t;
        return t;
    }

    // 监听器表同样是惰性 static，避免静态初始化顺序问题。
    static QHash<int, EntryListener> &listeners()
    {
        static QHash<int, EntryListener> l;
        return l;
    }

    static int nextListenerToken()
    {
        static int next = 1;
        return next++;
    }

    static void notifyRegistered(const Key &id)
    {
        // 取快照再回调：listener 里再挂/撤 listener 不会污染本次遍历。
        const QList<EntryListener> snapshot = listeners().values();
        for (const EntryListener &listener : snapshot)
            if (listener)
                listener(id);
    }

    // 启动期自注册绕过 valid()（编译期构造的对象不一定带校验函数）。
    template <typename E, typename K> friend struct AutoRegistrar;
};

// 构造时登记一个条目，供宏在静态初始化期触发。
template <typename Entry, typename Key = QString> struct AutoRegistrar
{
    AutoRegistrar(const Key &id, Entry entry)
    {
        StaticTable<Entry, Key>::table().insert(id, std::move(entry), nullptr, QString());
    }
};

class RegistryTree;

// 默认 area（对位 IntelliJ ExtensionPoint 的 area 缺省值）：find(id) 即 find(id, kDefaultArea)。
inline constexpr char kDefaultRegistryArea[] = "builtin";

// ==== RegistryNode ====
// 注册节点基类【范式拍板】：继承即自动注册/卸载，全体节点挂一棵树。
// 树是 contrib 层公共设施（registryTree()，进程一份、只读出口），不由业务包
// 或组合根逐节点传入；无 VSCode 对位，例外登记见 vscode-alignment.md §3。
//
// id 是**字符串**（不是封闭枚举）：各表在自己的头文件里声明常量
//   inline constexpr char kSourceRegistryId[] = "source";
// 于是"新增一张表"只新增一个文件，不改任何核心代码（VSCode 扩展点 id 同为字符串常量）。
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

// TU 末尾一行自注册：PS_AUTO_REGISTER(条目类型, 变量名, "id", 构造表达式)
// 变量名在 TU 内唯一。展开为匿名命名空间的静态对象。
#define PS_AUTO_REGISTER(EntryType, VarName, Id, Expr)                                                                 \
    namespace {                                                                                                        \
    const ::nextpilot::plotscope::workbench::AutoRegistrar<EntryType> g_ps_auto_##VarName{(Id), (Expr)};               \
    }
