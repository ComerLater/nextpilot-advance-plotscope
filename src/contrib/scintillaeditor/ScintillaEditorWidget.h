#pragma once

#include "workbench/common/editor/editorInput.h"
#include "workbench/services/editor/common/codeEditor.h"

#include "ScintillaEditBase.h"

#include <QElapsedTimer>
#include <QList>
#include <QMetaObject>
#include <QPointer>
#include <QSet>

class QFileSystemWatcher;

namespace nextpilot::plotscope::workbench {
class IThemeService;
class IStatusbarService;
class IDebugService;
class DebugModel;
}

namespace nextpilot::plotscope::scintillaeditor {

class ScintillaFindWidget;

// 基于 ScintillaEditBase（本身即 QAbstractScrollArea）的文本编辑器控件：行号、折叠、
// 缩进、Lua/Python 语法高亮，颜色随工作台主题切换。契约形状对齐其它 customEditor
// （save / dirty / 脏回调 / resource，见 ProtocolEditorProvider / PlotEditorProvider）。
// 直接继承 ScintillaEditBase，不多包一层 QWidget。
class ScintillaEditorWidget final : public ScintillaEditBase, public workbench::ICodeEditor
{
    Q_OBJECT
    Q_INTERFACES(nextpilot::plotscope::workbench::ICodeEditor)
public:
    ScintillaEditorWidget(nextpilot::plotscope::workbench::IThemeService *theme,
                          const nextpilot::plotscope::workbench::IResourceEditorInput &ref, QWidget *parent = nullptr,
                          nextpilot::plotscope::workbench::IStatusbarService *statusbar = nullptr);
    ~ScintillaEditorWidget() override;

    bool save();
    bool saveAs(const nextpilot::plotscope::workbench::IResourceEditorInput &ref);
    bool dirty() const;
    void setDirtyCallback(std::function<void(bool)> callback) { m_dirtyCallback = std::move(callback); }
    const nextpilot::plotscope::workbench::IResourceEditorInput &resource() const { return m_ref; }

    // 模型/视图分离（对位 TextFileEditor 的 applyModelText / markSaved）：
    // 共享 EditorInput 承载文本，视图从模型载入、编辑回写模型。
    QByteArray content();                        // SCI_GETTEXT，含内嵌 \0
    void applyModelText(const QByteArray &text); // SCI_SETTEXT + 置保存点
    // 跨视图同步：以局部替换写文本，保留 undo 栈（对位 QTextCursor 局部替换）；
    // 返回替换前的 (anchor, position) 供调用方恢复选区。
    struct Selection
    {
        Scintilla::Position anchor = 0;
        Scintilla::Position position = 0;
    };
    Selection selection() const;
    void setSelection(Selection sel);
    void replaceContentPreservingUndo(const QByteArray &text);
    void markSaved(); // SCI_SETSAVEPOINT + 清脏

    // 折行（对位 VSCode editor.action.toggleWordWrap）：切换自动折行并返回新状态。
    bool toggleWordWrap();
    bool isWordWrap() const;
    // 从焦点控件向上找所属的 Scintilla 编辑器（命令层用；focus 可能在内部控件）。
    static ScintillaEditorWidget *fromFocus(QWidget *focus);

    // ---- ICodeEditor（对位 VSCode editorBrowser.ts ICodeEditor 的调试所需子集）----
    bool hasModel() const override;
    QString modelUri() const override;
    QByteArray modelValue() const override;
    int currentLine() const override;
    QList<int> selectedLines() const override;

    // ---- 调试视图（对位 VSCode BreakpointEditorContribution / current-line decoration）----
    // 断点状态归 DebugModel；本 widget 仅监听 didChangeBreakpoints 画/清 decoration。
    // 经 provider 注入 IDebugService（contrib 只依赖 ps_minimal 公开面接口）。
    void setDebugService(nextpilot::plotscope::workbench::IDebugService *debug);
    void refreshBreakpoints();
    void refreshDebugLine();

    // 查找/替换（对位 VSCode FindController）：flags 为 SCFIND_* 组合（大小写/全词）。
    // find 命中后选中并返回 true；循环查找（到底从头续查）。
    bool find(const QString &query, bool previous, int flags);
    bool replaceSelection(const QString &replacement);
    int replaceAll(const QString &query, const QString &replacement, int flags);
    int matchesCount(const QString &query, int flags) const;
    QString selectedText() const;
    // 显示查找浮层（初始查询取当前选区），withReplace 展开替换行。
    void revealFind(bool withReplace);

private:
    ScintillaFindWidget *findWidget(bool create);

    void applyTheme();
    void configureLexer();
    void configureFolding();
    void onMarginClicked(Scintilla::Position position, Scintilla::KeyMod modifiers, int margin);
    void onCharAdded(int ch);
    void onUpdateUi();
    void updateCursorStatus();
    void onFileChanged(const QString &path);
    // 重挂文件监听：oldPath 非空时先移除旧路径（另存为换目标），再加新路径。
    void rewatchFile(const QString &path, const QString &oldPath = QString());
    void markDirty(bool dirty);
    bool writeTo(const QString &path);

    nextpilot::plotscope::workbench::IResourceEditorInput m_ref;
    nextpilot::plotscope::workbench::IThemeService *m_theme = nullptr;
    const char *m_language = nullptr; // 由 languageForPath 返回，静态字符串，非拥有
    QMetaObject::Connection m_themeConnection;
    bool m_dirty = false;
    std::function<void(bool)> m_dirtyCallback;
    QPointer<ScintillaFindWidget> m_findWidget;
    nextpilot::plotscope::workbench::IStatusbarService *m_statusbar = nullptr;
    QPointer<QFileSystemWatcher> m_fileWatcher;
    // 自保存写盘也会触发 fileChanged（异步）；记录写盘时刻，短时间窗口内的通知视为自写忽略。
    // 用时间戳而非计数：计数遇 Qt 合并写入会残留、watcher 失效会永久吞真实变更；时间窗口自愈。
    QElapsedTimer m_internalWriteTimer;
    qint64 m_lastInternalWriteMs = -1;

    // 调试视图：marker 0=断点、1=暂停行；margin 2=断点栏。
    // 断点集合归 DebugModel（对位 VSCode）；本 widget 只持服务指针画 decoration。
    nextpilot::plotscope::workbench::IDebugService *m_debug = nullptr;
    QMetaObject::Connection m_breakpointsConnection;
    QMetaObject::Connection m_debugLineConnection;
};

} // namespace nextpilot::plotscope::scintillaeditor
