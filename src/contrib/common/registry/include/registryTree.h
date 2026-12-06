#pragma once

// 全系统注册树（等价 rt_object kernel object container）。
//
// 唯一实例由 `registryTree()` 持有（函数局部 static，进程级一份）；业务包、装配层、
// minimal 都不持有，也拿不到挂载口子（attach/detach 私有，只对节点开放）。
// 树只存节点的**弱引用**（QPointer）：节点生命周期不归树管，进程退出时对象自灭、
// 树侧指针自动变空。
//
// 查找两轴（对位 IntelliJ ExtensionPoint 的 (id, area)）：
//   find(id, area)  精确定位一张表；同一棵树上 (id, area) 必须唯一（attach 校验）
//   findAll(id)     同 id 的全部节点（一类多表：内置 + 各扩展包各一张）
//   nodes()         全量枚举
//
// 本仓拍板：本类**无 VSCode 对位**。VSCode 没有"业务对象目录"这个设施，
// 硬对位只能对到 `platform/registry`（全局服务容器），语义是"服务"不是"目录"，
// 不要拿它套这里。对位的是形态：minimal 的 `viewsRegistry()` / `workbenchContributionsRegistry()`
// 同样是函数局部 static + 返回引用（views.cpp:212、contributions.cpp:170）。

#include "registryNode.h"

#include <QList>
#include <QPointer>

namespace nextpilot::plotscope::workbench {

class RegistryTree
{
    // 挂载/摘除只对节点开放：构造挂载、析构摘除。外部只能读（nodes/find/findAll/as），
    // 不能往树上塞东西——绕开节点构造的挂载路径不存在。
    friend class RegistryNode;

private:
    // 节点构造时自动调（RegistryNode 构造）。同一节点重复 attach 是空操作；
    // (id, area) 已被别的节点占用则拒绝（返回 false）——否则 find 会有歧义。
    bool attach(RegistryNode *node);
    // 节点析构时自动调（RegistryNode 析构）。
    void detach(RegistryNode *node);

public:
    // 全树枚举（按上树顺序；已亡节点自动跳过）。
    QList<RegistryNode *> nodes() const;

    // 按 (id, area) 精确找表。默认 area = kDefaultRegistryArea（"builtin"）。
    // char* 重载让各表头声明的 `inline constexpr char kXxxId[] = "xxx"` 直接可用。
    RegistryNode *find(const char *id, const char *area = kDefaultRegistryArea) const;
    RegistryNode *find(const QString &id, const QString &area = QString::fromLatin1(kDefaultRegistryArea)) const;

    // 取强类型表本体；节点不是具体 T 时返回 nullptr（dynamic_cast 兜底，不猜类型）。
    template <typename T>
    T *as(const QString &id, const QString &area = QString::fromLatin1(kDefaultRegistryArea)) const
    {
        return dynamic_cast<T *>(find(id, area));
    }

    // 同 id 的全部节点（一类多表时用）。
    QList<RegistryNode *> findAll(const QString &id) const;

    // 摘掉当前所有节点，仅测试用：保证用例之间树隔离（节点析构时不会再重复摘）。
    void clear();

    ~RegistryTree();

private:
    QList<QPointer<RegistryNode>> m_nodes;
};

// contrib 层唯一的注册树实例。形态对位 minimal 的 viewsRegistry()：
// static 对象 + 返回引用 + 无 setter —— 没有可替换的指针，也没有装配点。
inline RegistryTree &registryTree()
{
    static RegistryTree instance;
    return instance;
}

} // namespace nextpilot::plotscope::workbench
