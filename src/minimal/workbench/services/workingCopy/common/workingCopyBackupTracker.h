#pragma once

// 对位 VSCode workbench/services/workingCopy/common/workingCopyBackupTracker.ts：
// 崩溃恢复的枢纽（tracker）。四项职责逐字对位基准文件头注释：
//   - restoring backups that exist（恢复已存在的备份 → 重开会话）
//   - creating backups for modified working copies（脏副本落备份）
//   - deleting backups for saved working copies（保存后删备份）
//   - handling backups on shutdown（shutdown joinBackups）
//
// C++ 承载：进程级单例 + 装配期注入（对位基准构造注入 7 个服务）；Promise → 同步返回；
// Event → Qt signal；backupDelay 延迟 → QTimer；IDisposable → unique_ptr 订阅句柄。
// 基准：vs/workbench/services/workingCopy/common/workingCopyBackupTracker.ts:21-64/335-431；
//       electron-browser/workingCopyBackupTracker.ts（hot exit shutdown veto）。
//
// 分层：本类只依赖 services 层抽象（IEditorService / IWorkingCopyService /
// IWorkingCopyBackupService / IWorkingCopy），不 include contrib/files，符合依赖向下。

#include "workbench/services/workingCopy/common/workingCopyService.h"

#include <QObject>
#include <QTimer>
#include <QSet>

namespace nextpilot::plotscope::workbench {

class IEditorService;

class WorkingCopyBackupTracker : public QObject
{
    Q_OBJECT
public:
    static WorkingCopyBackupTracker &instance();

    // 装配期注入（对位基准构造注入 editorService / workingCopyService / backupService）。
    void setEditorService(IEditorService *editor);
    void setWorkingCopyService(WorkingCopyService *workingCopies);

    // 对位基准 WorkingCopyBackupTracker.restoreBackups / resolveBackupsToRestore：
    // 启动时枚举 getBackups，为每个还没有编辑器的备份重建编辑器并 resolve 回填内容、标脏。
    // 返回恢复的备份数量。
    int restoreBackups();

    // 对位基准 onWillShutdown → joinBackups()：冲刷所有 pending 备份，确保落盘完成。
    void joinBackups();

    // 备份延迟（毫秒，对位基准 getBackupDelay：默认 1000ms，untitled 立即）。默认 1000。
    void setBackupDelay(int msec);

private slots:
    // 对位基准 onDidChangeDirty：脏 → scheduleBackup；干净 → discardBackup。
    void onDidChangeDirty(IWorkingCopy *workingCopy);
    // 对位基准 onDidChangeContent：内容变化 → 更新内容版本并调度备份。
    void onDidChangeContent(IWorkingCopy *workingCopy);
    // 对位基准 onDidSave（workingCopyService.ts:55）：保存成功 → 撤销 pending 并丢备份，
    // 防抖窗口内保存时避免定时器到点把旧内容写回备份（真实竞态防护）。
    void onDidSave(IWorkingCopy *workingCopy, const IWorkingCopySaveEvent &event);

private:
    WorkingCopyBackupTracker();
    void scheduleBackup(IWorkingCopy *workingCopy);
    void flushBackup(IWorkingCopy *workingCopy);

    IEditorService *m_editor = nullptr;
    WorkingCopyService *m_workingCopies = nullptr;
    // 待落备份的工作副本（对位基准 mapResourceToPendingBackupOperations）。
    QSet<IWorkingCopy *> m_pending;
    QTimer m_backupTimer;
    int m_backupDelay = 1000;
};

} // namespace nextpilot::plotscope::workbench
