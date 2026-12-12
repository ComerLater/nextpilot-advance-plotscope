#pragma once

#include "workbench/common/editor/editorInput.h"
#include "workbench/services/editor/common/codeEditor.h"
#include "base/common/lifecycle.h"

#include "ScintillaEditBase.h"

#include <QElapsedTimer>
#include <QList>
#include <QMetaObject>
#include <QPointer>
#include <QSet>

class QFileSystemWatcher;

namespace nextpilot::plotscope::workbench {
class ILanguageService;
class IThemeService;
class IStatusbarService;
class IDebugService;
class DebugModel;
class IConfigurationService;
}
namespace nextpilot::plotscope::files {
class IFileService;
}

namespace nextpilot::plotscope::scintillaeditor {

class ScintillaFindWidget;
class ScintillaMinimap;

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
                          nextpilot::plotscope::workbench::IStatusbarService *statusbar = nullptr,
                          nextpilot::plotscope::workbench::ILanguageService *languages = nullptr,
                          nextpilot::plotscope::workbench::IConfigurationService *configuration = nullptr);
    ~ScintillaEditorWidget() override;

    // 注入 platform IFileService：外部变更监听改走契约 IFileService.watch/onDidFilesChange
    // （对位 VSCode TextFileEditor）。无 service 时回退自管 QFileSystemWatcher（独立测试构造）。
    void setFileService(nextpilot::plotscope::files::IFileService *service);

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

    // minimap（对位 VSCode editor.minimap.enabled）：默认开。切换时同步右侧留白与重绘。
    void setMinimapEnabled(bool enabled);
    bool isMinimapEnabled() const;

    // ---- ICodeEditor（对位 VSCode editorBrowser.ts ICodeEditor 的调试所需子集）----
    bool hasModel() const override;
    QString modelUri() const override;
    QByteArray modelValue() const override;
    int currentLine() const override;
    QList<int> selectedLines() const override;

    // ICodeEditor 状态栏数据源与可写入面（对位 VSCode editorStatus.ts 6 项）。
    QString encoding() const override { return m_encoding; }
    QString eol() const override { return m_eol; }
    QString languageId() const override { return m_languageId; }
    int tabSize() const override { return m_tabSize; }
    bool insertSpaces() const override { return m_insertSpaces; }
    void setEncoding(const QString &encoding) override;
    void setEol(const QString &eol) override;
    void setLanguageId(const QString &languageId) override;
    void setIndentation(int tabSize, bool insertSpaces) override;
    void revealLine(int lineNumber) override;
    void revealPosition(int lineNumber, int column) override;
    // 对位 ICodeEditor.trigger：内建命令 id → Scintilla 消息（剪贴板/全选/撤销重做）。
    void trigger(const QString &source, const QString &handlerId) override;
    // 状态变化通知：刷新 cursor/状态栏（对位 editorStatus 监听 model 状态变更）。
    void notifyStatusChanged();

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

protected:
    // 跟随控件尺寸重排 minimap 几何与 Scintilla 右侧留白。
    void resizeEvent(QResizeEvent *event) override;

private:
    ScintillaFindWidget *findWidget(bool create);
    // minimap 懒创建 + 几何同步；enabled=false 时隐藏并收回右侧留白。
    void syncMinimap();
    // 读 editor.minimap.* 配置并应用（对位 VSCode IEditorMinimapOptions）。
    void applyMinimapConfig();

    void applyTheme();
    // firstLine 参与语言判定的第四级（content sniffing）：由调用方从已装载内容取首行，
    // 语言服务按 files.associations → 路径关联 → firstLine → plaintext 裁决。
    void configureLexer(const QString &firstLine);
    void configureFolding();
    void onMarginClicked(Scintilla::Position position, Scintilla::KeyMod modifiers, int margin);
    void onCharAdded(int ch);
    void onUpdateUi();
    void updateCursorStatus();
    void onFileChanged(const QString &path);
    // 安装外部变更监听：有 IFileService 走契约 watch + onDidFilesChange，否则自管 QFileSystemWatcher。
    void installFileWatch();
    // 重挂文件监听：oldPath 非空时先移除旧路径（另存为换目标），再加新路径。
    void rewatchFile(const QString &path, const QString &oldPath = QString());
    void markDirty(bool dirty);
    bool writeTo(const QString &path);

    nextpilot::plotscope::workbench::IResourceEditorInput m_ref;
    nextpilot::plotscope::workbench::IThemeService *m_theme = nullptr;
    // 当前 languageId（由 ILanguageService 判定，对位 VSCode editor 的 languageId）。
    QString m_languageId;
    // 状态栏编辑器项状态（对位 ITextModel.getEncoding/getEOL/getOptions）：真实承载并可切换。
    QString m_encoding = QStringLiteral("UTF-8");
    QString m_eol = QStringLiteral("\n");
    int m_tabSize = 4;
    bool m_insertSpaces = true;
    // 语言判定面；空时按纯文本显示（不装 lexer，也不自猜后缀）。
    nextpilot::plotscope::workbench::ILanguageService *m_languages = nullptr;
    QMetaObject::Connection m_themeConnection;
    bool m_dirty = false;
    std::function<void(bool)> m_dirtyCallback;
    QPointer<ScintillaFindWidget> m_findWidget;
    // minimap（右侧缩略图）：默认启用，懒创建。QPointer 随父子析构自动失效。
    QPointer<ScintillaMinimap> m_minimap;
    bool m_minimapEnabled = true;
    // editor.minimap.* 配置镜像（对位 IEditorMinimapOptions）：懒创建时推给 minimap。
    bool m_minimapRenderCharacters = true;
    bool m_minimapSliderMouseOver = true;
    int m_minimapMaxColumn = 120;
    // 配置服务（对位 VSCode IConfigurationService）：读 editor.minimap.* 设置。
    nextpilot::plotscope::workbench::IConfigurationService *m_configuration = nullptr;
    std::unique_ptr<nextpilot::plotscope::base::IDisposable> m_configSubscription;
    nextpilot::plotscope::workbench::IStatusbarService *m_statusbar = nullptr;
    nextpilot::plotscope::files::IFileService *m_fileService = nullptr;
    // 契约 watch 句柄：watch(path) 的撤销句柄 + onDidFilesChange 的订阅句柄。
    std::unique_ptr<nextpilot::plotscope::base::IDisposable> m_fileWatchHandle;
    std::unique_ptr<nextpilot::plotscope::base::IDisposable> m_fileChangeSubscription;
    // 无 IFileService 时回退的自管 watcher（独立测试构造）。
    QPointer<QFileSystemWatcher> m_fileWatcher;
    // 自保存写盘也会触发 fileChanged（异步）。Windows 上多次写盘常被 QFileSystemWatcher
    // 合并成一次通知，纯时间窗会把随后的真实外部变更一并吞掉（CI 实测 flaky）。
    // 改为内容比对：记录上次已知内容，通知到达时内容未变视为自写/重复通知，
    // 内容已变才提示外部变更；既不受通知延迟影响，也能自愈 watcher 重挂。
    QByteArray m_knownContent;
    bool m_hasKnownContent = false;

    // 调试视图：marker 0=断点、1=暂停行；margin 2=断点栏。
    // 断点集合归 DebugModel（对位 VSCode）；本 widget 只持服务指针画 decoration。
    nextpilot::plotscope::workbench::IDebugService *m_debug = nullptr;
    QMetaObject::Connection m_breakpointsConnection;
    QMetaObject::Connection m_debugLineConnection;
};

} // namespace nextpilot::plotscope::scintillaeditor
