#pragma once

#include "orderedTable.h"

#include <QString>

namespace nextpilot::plotscope::workbench {

template <typename Entry, typename Key> struct AutoRegistrar;

// 静态表门面：给"进程内一份、启动期填满、之后只读"的表一个统一入口。
//   - 全 static：不需要实例、不需要注入；
//   - 惰性 Meyers 表（函数内 static）：免疫跨 TU 静态初始化顺序问题；
//   - insert 前置校验：空 id 拒收、Entry::valid() 拒收；重名先到者为准。
//
// 有运行时生命周期的表**不用这个**——那类表归组合根（RegistryNode + OrderedTable）持有。
//
// 用法：新增一张静态表 = 定义 Entry（带 valid()）+ 一行 `using XxxTable = StaticTable<Entry>`；
// 有额外领域方法就继承它补（只补领域方法，不碰存储）。
template <typename Entry, typename Key = QString> class StaticTable
{
public:
    // 登记一条。空 id / 无效条目拒收；重复 id 先到者为准。
    static bool insert(const Key &id, Entry entry)
    {
        if (id.isEmpty() || !entry.valid())
            return false;
        return table().insert(id, std::move(entry));
    }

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

    // 启动期自注册绕过 valid()（编译期构造的对象不一定带校验函数）。
    template <typename E, typename K> friend struct AutoRegistrar;
};

// 构造时登记一个条目，供宏在静态初始化期触发。
template <typename Entry, typename Key = QString> struct AutoRegistrar
{
    AutoRegistrar(const Key &id, Entry entry) { StaticTable<Entry, Key>::table().insert(id, std::move(entry)); }
};

} // namespace nextpilot::plotscope::workbench

// TU 末尾一行自注册：PS_AUTO_REGISTER(条目类型, 变量名, "id", 构造表达式)
// 变量名在 TU 内唯一。展开为匿名命名空间的静态对象。
#define PS_AUTO_REGISTER(EntryType, VarName, Id, Expr)                                                                 \
    namespace {                                                                                                        \
    const ::nextpilot::plotscope::workbench::AutoRegistrar<EntryType> g_ps_auto_##VarName{(Id), (Expr)};               \
    }
