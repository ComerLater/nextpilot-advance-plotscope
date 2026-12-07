#include "ScintillaEditorContribution.h"

#include "ScintillaEditorProvider.h"
#include "ScintillaEditorWidget.h"
#include "platform/commands/common/commands.h"
#include "platform/files/common/files.h"
#include "platform/theme/common/themeService.h"
#include "workbench/common/contributions.h"
#include "workbench/contrib/debug/common/debugModel.h"
#include "workbench/services/editor/browser/editorResolverService.h"
#include "workbench/services/statusbar/browser/statusbar.h"

#include <QApplication>
#include <QDebug>
#include <QWidget>

#include <memory>

namespace nextpilot::plotscope::scintillaeditor {

namespace {
constexpr const char *kOwner = "core.scintillaEditor";
constexpr const char *kViewType = "editor.scintilla";
// 高于 Lua 编辑器(10)与内置文本(0)：.py/.lua 统一由 Scintilla 接管（Lexilla Lua/Python lexer）。
// 运行/调试按钮在后续 issue 迁到命令层；本期先把编辑面与保存契约统一。
constexpr int kPriority = 20;
} // namespace

ScintillaEditorContribution::ScintillaEditorContribution(
    const nextpilot::plotscope::instantiation::ServicesAccessor &accessor)
{
    using namespace nextpilot::plotscope;
    m_registry = accessor.get(workbench::Extensions::EditorResolverService);
    auto *theme = accessor.get(workbench::Extensions::ThemeService);
    // 只取 statusbar 公开接口（对位 VSCode IStatusbarService），不碰外壳实现类型 StatusbarService，
    // 遵守 src/contrib/AGENTS.md:24「contrib 只链 ps_minimal 公开面、不链外壳实现」。
    // 接口读回面已在 Workbench::startup 早期（Starting contribution 之前）就位。
    m_statusbar = accessor.get(workbench::Extensions::StatusbarService);
    if (!m_registry)
        return;

    workbench::IWebviewEditor editor;
    editor.viewType = QString::fromLatin1(kViewType);
    editor.displayName = QStringLiteral("Scintilla Text Editor");
    editor.owner = QString::fromLatin1(kOwner);
    // .py/.lua 都由 Scintilla 接管；Lua lexer 由 Lexilla 提供（高亮/折叠/缩进）。
    workbench::ContributedEditorSelector pySelector;
    pySelector.filenamePattern = QStringLiteral("*.py");
    editor.selector.append(pySelector);
    workbench::ContributedEditorSelector luaSelector;
    luaSelector.filenamePattern = QStringLiteral("*.lua");
    editor.selector.append(luaSelector);
    editor.priority = kPriority;

    // 光标位置项：对位 VSCode editorStatus 贡献的全局项——addEntry(entry, id, alignment) 注册一次。
    // 原实现走具体类 StatusbarService::registerSpec（外壳实现），现改公开接口 addEntry：
    // 基准 addEntry 即登记（壳侧已回归此语义），返回 accessor 持有以便 dispose 撤销。
    // widget 侧经 IStatusbarService::updateEntry(id, text) 推 Ln/Col 运行态文案。
    if (m_statusbar)
    {
        workbench::IStatusbarEntry cursor;
        cursor.name = QStringLiteral("Editor Cursor Position");
        cursor.text = QStringLiteral("Ln 1, Col 1");
        cursor.ariaLabel = cursor.text;
        m_cursorEntry = m_statusbar->addEntry(cursor, QStringLiteral("editor.scintilla.cursor"),
                                              workbench::StatusbarAlignment::RIGHT);
    }

    // 对位 VSCode BreakpointEditorContribution 注入 IDebugService（contrib 只依赖 ps_minimal 公开面接口）。
    auto *debug = accessor.get(workbench::Extensions::DebugService);
    // 对位 VSCode TextFileWorkingCopy：文本读盘经 platform IFileService 注入。
    m_provider =
        std::make_unique<ScintillaEditorProvider>(theme, m_statusbar, debug, accessor.get(files::kFileService));
    m_registration = m_registry->registerEditor(editor, m_provider.get());

    // 对位 VSCode `editor.action.toggleWordWrap`（workbench/contrib/codeEditor/browser/toggleWordWrap.ts:55）：
    // 作用于当前聚焦的 Scintilla 编辑器；handler 现取焦点，不捕获构造期对象。
    m_wordWrapCommand = nextpilot::plotscope::commands::commandsRegistry().registerCommand(
        QStringLiteral("editor.action.toggleWordWrap"),
        [](const nextpilot::plotscope::instantiation::ServicesAccessor &, const QVariantMap &) {
            ScintillaEditorWidget *editor = ScintillaEditorWidget::fromFocus(QApplication::focusWidget());
            return QVariant(editor ? editor->toggleWordWrap() : false);
        });

    // 对位 VSCode `actions.find`（findController.ts:61 / Ctrl+F）：显示查找浮层。
    m_findCommand = nextpilot::plotscope::commands::commandsRegistry().registerCommand(
        QStringLiteral("actions.find"),
        [](const nextpilot::plotscope::instantiation::ServicesAccessor &, const QVariantMap &args) {
            ScintillaEditorWidget *editor = ScintillaEditorWidget::fromFocus(QApplication::focusWidget());
            // 对位基准 findController.ts:573/1022 的 `!editor.hasModel()` 早退：
            // 无模型（空编辑器）不显示查找浮层。基准的 readOnly 早退无 C++ 对位
            // （ScintillaEditorWidget 无 readOnly 选项，属 C++/Qt 差异豁免）。
            if (!editor || !editor->hasModel())
                return QVariant(false);
            editor->revealFind(args.value(QStringLiteral("replace")).toBool());
            return QVariant(true);
        });

    // 对位 VSCode `editor.action.startFindReplaceAction`（findController.ts:1004 / Ctrl+H）：
    // 独立命令（基准 FIND_IDS.StartFindReplaceAction），显示带替换行的查找浮层。
    // 键位在 workbench 默认表声明；这里只注册命令 handler，与 Ctrl+F 的两条命令并列。
    m_findReplaceCommand = nextpilot::plotscope::commands::commandsRegistry().registerCommand(
        QStringLiteral("editor.action.startFindReplaceAction"),
        [](const nextpilot::plotscope::instantiation::ServicesAccessor &, const QVariantMap &) {
            ScintillaEditorWidget *editor = ScintillaEditorWidget::fromFocus(QApplication::focusWidget());
            // 对位基准 findController.ts:1022 的 `!editor.hasModel()` 早退（readOnly 无 C++ 对位）。
            if (!editor || !editor->hasModel())
                return QVariant(false);
            editor->revealFind(true);
            return QVariant(true);
        });
}

void ScintillaEditorContribution::dispose()
{
    // IDisposable 析构不自动触发撤销 lambda（对位 VSCode dispose 契约）：
    // 必须显式 dispose() 再 reset()，否则命令/编辑器声明会残留在全局注册表。
    if (m_findReplaceCommand)
        m_findReplaceCommand->dispose();
    m_findReplaceCommand.reset();
    if (m_findCommand)
        m_findCommand->dispose();
    m_findCommand.reset();
    if (m_wordWrapCommand)
        m_wordWrapCommand->dispose();
    m_wordWrapCommand.reset();
    if (m_registration)
        m_registration->dispose();
    m_registration.reset();
    m_provider.reset();
    // 撤销 addEntry 登记的项（dispose 内部 deleteLater，不重复 delete）。
    if (m_cursorEntry)
        m_cursorEntry->dispose();
}

} // namespace nextpilot::plotscope::scintillaeditor

namespace {

// 自注册 TU：静态对象在加载期把本贡献注册进 workbench（对位 VSCode 的模块副作用导入）。
// 构造函数标 noexcept —— registerWorkbenchContribution2 只是往 registry 塞 descriptor，
// 不抛异常；同时满足 clang-tidy 23 的 bugprone-throwing-static-initialization（静态初
// 始化不可抛），避免在升级后的 CI 上报 finding。对位 PlotEditorContribution.cpp 的同款修法。
struct ScintillaEditorContributionRegistrar
{
    ScintillaEditorContributionRegistrar() noexcept
    {
        using namespace nextpilot::plotscope;
        workbench::registerWorkbenchContribution2(
            QStringLiteral("core.scintillaEditor"),
            [](const instantiation::ServicesAccessor &a) {
                // make_unique 内的 new 由 std 管理异常语义，
                // 避免 clang-tidy 23 的 unhandled-exception-at-new；
                // release 后裸指针交回 descriptor factory，语义不变。
                return std::make_unique<scintillaeditor::ScintillaEditorContribution>(a).release();
            },
            workbench::WorkbenchPhase::BlockStartup);
    }
};
[[maybe_unused]] const ScintillaEditorContributionRegistrar g_scintillaEditorContributionRegistered;

} // namespace
