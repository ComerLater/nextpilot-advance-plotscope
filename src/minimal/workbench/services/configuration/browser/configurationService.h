#pragma once

// VSCode `workbench/services/configuration/browser/configurationService.ts` 的 WorkspaceService 对位
// （基准 export class WorkspaceService 全库唯一在该文件；platform/workspace/common/workspace.ts 只有数据结构）。
// 接口 IWorkspaceContextService 在 platform/workspace/common/workspace.h。

#include "platform/workspace/common/workspace.h"

#include <QObject>

namespace nextpilot::plotscope::workspace {

// IWorkspaceContextService 的默认实现。文件夹在构造时注入并规范化（去尾斜杠、去重），
// 之后只读；实例归组合根，非全局单例。
class WorkspaceService final : public QObject, public IWorkspaceContextService
{
    Q_OBJECT
public:
    explicit WorkspaceService(const QStringList &folders = {}, QObject *parent = nullptr);

    QStringList workspaceFolders() const override;
    QString rootPath() const override;
    bool isMultiRoot() const override;
    bool isEmpty() const override;
    int indexOf(const QString &folder) const override;

private:
    const QStringList m_folders;
};

} // namespace nextpilot::plotscope::workspace
