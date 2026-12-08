#pragma once

// 对位 VSCode workbench/services/workingCopy/common/workingCopyBackupTracker.ts：
// 崩溃恢复的枢纽（tracker）。四项职责逐字对位基准文件头注释：
//   - restoring backups that exist（恢复已存在的备份 → 重开会话）
//   - creating backups for modified working copies（脏副本落备份）
//   - deleting backups for saved working copies（保存后删备份）
//   - handling backups on shutdown（shutdown joinBackups）
//
// C++ 承载：进程级单例 + 装配期注入（本仓仅注入实际需要的 editorService / workingCopyService
// 两个；基准构造注入的 fileService/logService/lifecycleService 等在本仓无对应场景，不注入空壳）；
// Promise → 同步返回；Event → Qt signal；backupDelay 延迟 → QTimer；IDisposable → unique_ptr 订阅句柄。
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

    // 全局备份延迟（毫秒，对位基准 getBackupDelay 的默认分支：1000ms）。本仓不分类型，
    // 无基准的 untitled 立即延迟分支（无该场景，不造空壳）。
    void setBackupDelay(int msec);

private slots:
    // 对位基准 onDidUnregister（tracker.ts:57）：注销时撤销 pending，避免 m_pending
    // 残留已释放的裸指针（UAF）；是否丢弃备份由保存/discard 链路决定，此处不丢。
    void onDidUnregister(IWorkingCopy *workingCopy);
    // 对位基准 onDidChangeDirty：脏 → scheduleBackup；干净 → discardBackup。
    void onDidChangeDirty(IWorkingCopy *workingCopy);
    // 对位基准 onDidChangeContent：内容变化 → 更新内容版本并调度备份。
    void onDidChangeContent(IWorkingCopy *workingCopy);
    // 本仓防抖竞态增强（基准 tracker 不订阅 onDidSave，靠 dirty 语义删备份）：保存成功
    // 时撤销 pending 并丢备份，防抖窗口内保存避免定时器到点把旧内容写回备份。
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
