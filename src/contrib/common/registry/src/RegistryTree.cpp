#include "RegistryTree.h"

namespace nextpilot::plotscope::workbench {

RegistryTree::~RegistryTree()
{
    // 树先亡（组合根成员销毁顺序不保证）时通知节点摘掉反向指针，
    // 之后节点析构就不会再 touch 这棵已亡的树。
    for (const auto &ptr : m_nodes)
        if (ptr)
            ptr->m_tree = nullptr;
}

bool RegistryTree::attach(RegistryNode *node)
{
    if (!node)
        return false;
    for (const auto &ptr : m_nodes)
    {
        if (ptr == node)
            return true; // 重复 attach 空操作
        // (id, name) 唯一：否则 find 有歧义（rt_object 的同一 type 下 name 唯一）。
        if (ptr && ptr->id() == node->id() && ptr->area() == node->area())
            return false;
    }
    m_nodes.append(QPointer<RegistryNode>(node));
    node->m_tree = this;
    return true;
}

void RegistryTree::detach(RegistryNode *node)
{
    if (!node)
        return;
    for (int i = 0; i < m_nodes.size(); ++i)
    {
        if (m_nodes.at(i) == node)
        {
            m_nodes.removeAt(i);
            break;
        }
    }
    if (node->m_tree == this)
        node->m_tree = nullptr;
}

QList<RegistryNode *> RegistryTree::nodes() const
{
    QList<RegistryNode *> out;
    // QPointer 弱引用：亡节点自动跳过。
    for (const auto &ptr : m_nodes)
        if (ptr)
            out.append(ptr.data());
    return out;
}

RegistryNode *RegistryTree::find(const char *id, const char *area) const
{
    return find(QString::fromLatin1(id), QString::fromLatin1(area));
}

RegistryNode *RegistryTree::find(const QString &id, const QString &area) const
{
    for (const auto &ptr : m_nodes)
        if (ptr && ptr->id() == id && ptr->area() == area)
            return ptr.data();
    return nullptr;
}

QList<RegistryNode *> RegistryTree::findAll(const QString &id) const
{
    QList<RegistryNode *> out;
    for (const auto &ptr : m_nodes)
        if (ptr && ptr->id() == id)
            out.append(ptr.data());
    return out;
}

void RegistryTree::clear()
{
    // 先快照再逐个 detach：detach 会改 m_nodes，同时把节点的反向指针清空，
    // 之后节点析构走"树已不在"分支。
    const QList<QPointer<RegistryNode>> snapshot = m_nodes;
    for (const QPointer<RegistryNode> &ptr : snapshot)
        if (ptr)
            detach(ptr.data());
    m_nodes.clear();
}

} // namespace nextpilot::plotscope::workbench
