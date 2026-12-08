#pragma once

// 对位 VSCode workbench/services/history/common/history.ts（GoFilter / GoScope /
// IHistoryService）与 browser/historyService.ts（HistoryService 导航栈）。
//
// 实现范围（语言差异）：基准导航栈依赖 IEditorService/IEditorGroupsService 的完整编辑器组
// 导航；本仓 IEditorService.openEditor(viewType, ref) 已是真实打开链路，history 以
// (viewType, ref) 记录条目、goBack/goForward 时重新 openEditor 即可对位（功能结果一致）。
// Promise → 同步返回；Event → Qt 信号；URI → QString 承载。
// 基准：vs/workbench/services/history/common/history.ts:19-141、browser/historyService.ts:453-466。

#include "base/common/lifecycle.h"
#include "workbench/common/editor/editorInput.h"

#include <QObject>
#include <QString>
#include <QVector>
#include <functional>
#include <memory>

namespace nextpilot::plotscope::workbench {

class IEditorService;

// 对位基准 history.ts:19 GoFilter（导航来源过滤）。
enum class GoFilter
{
    None = 0,
    Edits,
    Navigation
};

// 对位基准 history.ts:44 GoScope（导航作用域）。
enum class GoScope
{
    Default = 0,
    EditorGroup,
    Editor
};

// 一条导航历史：viewType + 资源输入（对位基准 EditorInput | IResourceEditorInput）。
struct HistoryEntry
{
    QString viewType;
    IResourceEditorInput ref;
};

// 对位基准 IHistoryService（history.ts:62）：进程级单例 instance()（同 search/debug 惯例），
// 注入 IEditorService 取真实打开链路；workspaceFolder 以回调注入（本仓单根，避免反向依赖 Workbench）。
class HistoryService : public QObject
{
    Q_OBJECT
public:
    static HistoryService &instance();

    // 装配期注入依赖（对位基准构造注入 IEditorService / IWorkspaceContextService）。
    void setEditorService(IEditorService *editor);
    void setWorkspaceFolderProvider(std::function<QString()> provider);

    // 对位基准 IHistoryService.goForward/goBack/goPrevious/goLast（history.ts:69/74/82/87）。
    bool goForward(GoFilter filter = GoFilter::None);
    bool goBack(GoFilter filter = GoFilter::None);
    bool goPrevious(GoFilter filter = GoFilter::None);
    bool goLast(GoFilter filter = GoFilter::None);

    // 对位基准 reopenLastClosedEditor（history.ts:92）。
    bool reopenLastClosedEditor();

    // 对位基准 getHistory / removeFromHistory（history.ts:97/102）。
    QVector<HistoryEntry> getHistory() const;
    void removeFromHistory(const IResourceEditorInput &ref);

    // 对位基准 getLastActiveWorkspaceRoot / getLastActiveFile（history.ts:110/117）。
    // authorityFilter 对位基准第二参数：本仓 resource 为本地路径/自定义 scheme 字符串，
    // 无 URI authority 概念，保留参数形态但仅在非空时按 "scheme://authority" 前缀过滤。
    QString getLastActiveWorkspaceRoot(const QString &schemeFilter = QString(),
                                       const QString &authorityFilter = QString()) const;
    QString getLastActiveFile(const QString &schemeFilter = QString(),
                              const QString &authorityFilter = QString()) const;

    // 对位基准 openNextRecentlyUsedEditor / openPreviouslyUsedEditor（history.ts:124/131）。
    bool openNextRecentlyUsedEditor();
    bool openPreviouslyUsedEditor();

    // 对位基准 clear / clearRecentlyOpened（history.ts:136/141）。
    void clear();
    void clearRecentlyOpened();

    // 导航栈写入口：由 EditorService.openEditor 成功后调用（对位基准 HistoryService 监听
    // onDidOpenEditor 入栈）；关闭入口由编辑器关闭链路调用，供 reopenLastClosedEditor。
    void notifyOpened(const QString &viewType, const IResourceEditorInput &ref);
    void notifyClosed(const QString &viewType, const IResourceEditorInput &ref);

Q_SIGNALS:
    void didChangeHistory();

private:
    HistoryService() = default;
    bool navigateTo(int index);
    int findEntry(const IResourceEditorInput &ref) const;

    IEditorService *m_editor = nullptr;
    std::function<QString()> m_workspaceFolder;
    QVector<HistoryEntry> m_history;
    int m_index = -1;               // 当前游标；-1 表示栈空
    int m_previousIndex = -1;       // 对位基准 previousIndex：goPrevious 在两点间 toggle 用
    QVector<HistoryEntry> m_closed; // 最近关闭，reopen 用
};

} // namespace nextpilot::plotscope::workbench
