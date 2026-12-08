#include "workingCopyService.h"

namespace nextpilot::plotscope::workbench {

WorkingCopyService &WorkingCopyService::instance()
{
    static WorkingCopyService service;
    return service;
}

WorkingCopyService::WorkingCopyService() = default;

std::unique_ptr<base::IDisposable> WorkingCopyService::registerWorkingCopy(IWorkingCopy *workingCopy)
{
    if (!workingCopy)
        return nullptr;
    const IWorkingCopyIdentifier id = workingCopy->identifier();
    // 对位基准 registerWorkingCopy：同 resource+typeId 重复登记拒绝。
    if (get(id))
        return nullptr;

    m_workingCopies.append(workingCopy);
    m_byResource[id.resource].append(workingCopy);

    emit didRegister(workingCopy);
    if (workingCopy->isDirty())
        emit didChangeDirty(workingCopy);

    // 对位基准 toDisposable：撤销登记并发 onDidUnregister（幂等）。
    return base::toDisposable([this, workingCopy]() {
        unregisterWorkingCopy(workingCopy);
        emit didUnregister(workingCopy);
    });
}

void WorkingCopyService::unregisterWorkingCopy(IWorkingCopy *workingCopy)
{
    const IWorkingCopyIdentifier id = workingCopy->identifier();
    m_workingCopies.removeOne(workingCopy);
    auto &list = m_byResource[id.resource];
    list.removeOne(workingCopy);
    if (list.isEmpty())
        m_byResource.remove(id.resource);
    // 对位基准：被注销的脏副本无法再计入模型，发一次脏变化通知。
    if (workingCopy->isDirty())
        emit didChangeDirty(workingCopy);
}

QVector<IWorkingCopy *> WorkingCopyService::workingCopies() const { return m_workingCopies; }

int WorkingCopyService::dirtyCount() const
{
    int count = 0;
    for (IWorkingCopy *wc : m_workingCopies)
        if (wc->isDirty())
            ++count;
    return count;
}

QVector<IWorkingCopy *> WorkingCopyService::dirtyWorkingCopies() const
{
    QVector<IWorkingCopy *> result;
    for (IWorkingCopy *wc : m_workingCopies)
        if (wc->isDirty())
            result.append(wc);
    return result;
}

bool WorkingCopyService::hasDirty() const
{
    for (IWorkingCopy *wc : m_workingCopies)
        if (wc->isDirty())
            return true;
    return false;
}

bool WorkingCopyService::isDirty(const QString &resource, const QString &typeId) const
{
    for (IWorkingCopy *wc : m_workingCopies)
    {
        const IWorkingCopyIdentifier id = wc->identifier();
        if (id.resource == resource && (typeId.isEmpty() || id.typeId == typeId))
            return wc->isDirty();
    }
    return false;
}

bool WorkingCopyService::has(const IWorkingCopyIdentifier &identifier) const { return get(identifier) != nullptr; }

bool WorkingCopyService::has(const QString &resource) const { return m_byResource.contains(resource); }

IWorkingCopy *WorkingCopyService::get(const IWorkingCopyIdentifier &identifier) const
{
    if (!m_byResource.contains(identifier.resource))
        return nullptr;
    for (IWorkingCopy *wc : m_byResource.value(identifier.resource))
        if (wc->identifier().typeId == identifier.typeId)
            return wc;
    return nullptr;
}

QVector<IWorkingCopy *> WorkingCopyService::getAll(const QString &resource) const
{
    return m_byResource.value(resource);
}

void WorkingCopyService::notifyChanged(IWorkingCopy *workingCopy)
{
    if (!has(workingCopy->identifier()))
        return;
    emit didChangeContent(workingCopy);
    // 对位基准 workingCopy.onDidChangeDirty：脏态**任何**变化（变脏或变干净）都 fire，
    // 订阅者自行读 isDirty() 判方向（tracker 据此在变干净时 discardBackup）。
    emit didChangeDirty(workingCopy);
}

void WorkingCopyService::notifySaved(IWorkingCopy *workingCopy, const IWorkingCopySaveEvent &event)
{
    // 对位基准 workingCopyService.ts:203：仅转发**已登记**workingCopy 的 onDidSave。
    if (!workingCopy || !has(workingCopy->identifier()))
        return;
    emit didSave(workingCopy, event);
}

} // namespace nextpilot::plotscope::workbench
