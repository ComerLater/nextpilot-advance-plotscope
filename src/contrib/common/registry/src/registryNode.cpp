#include "registryNode.h"
#include "registryTree.h"

namespace nextpilot::plotscope::workbench {

RegistryNode::RegistryNode(const QString &id, const QString &name, const QString &area, QObject *parent)
    : QObject(parent), m_id(id), m_name(name), m_area(area)
{
    // 构造即上树：继承即注册（rt_object 范式）。挂到 contrib 层唯一的 registryTree()，
    // 业务类不用再被谁转手传树，装配层也不需要知道这件事。
    registryTree().attach(this);
}

RegistryNode::~RegistryNode()
{
    // 析构自动摘除；树先亡时 m_tree 已被 RegistryTree 析构清空，跳过即可。
    if (m_tree)
        m_tree->detach(this);
}

} // namespace nextpilot::plotscope::workbench
