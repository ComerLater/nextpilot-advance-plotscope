#include "ScintillaEditorContribution.h"

#include "ScintillaEditorProvider.h"
#include "ScintillaEditorWidget.h"
#include "platform/commands/common/commands.h"
#include "platform/theme/common/themeService.h"
#include "workbench/common/contributions.h"
#include "workbench/browser/parts/statusbar/statusbarPart.h"
#include "workbench/services/editor/browser/editorResolverService.h"
#include "workbench/services/extensions/common/extensionContributions.h"

#include <QApplication>
#include <QDebug>
#include <QWidget>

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
    // 对位 VSCode editorStatus 贡献：状态栏光标项由 contribution 注册**一次**（全局单例项），
    // 非每个 editor view 各注册。Starting 阶段状态栏服务以 StatusbarSpecs 登记可取。
    // 本仓 registerSpec 即 StatusBarItem::show() 的底层，条目进 m_specs 后由 updateEntry/flash 推运行态文案。
    m_statusbar = accessor.get(workbench::Extensions::StatusbarSpecs);
    if (!m_registry)
        return;

    workbench::IExtensionContributions doc;
    workbench::IWebviewEditor editor;
    editor.viewType = QString::fromLatin1(kViewType);
    editor.displayName = QStringLiteral("Scintilla Text Editor");
    // .py/.lua 都由 Scintilla 接管；Lua lexer 由 Lexilla 提供（高亮/折叠/缩进）。
    workbench::ContributedEditorSelector pySelector;
    pySelector.filenamePattern = QStringLiteral("*.py");
    editor.selector.append(pySelector);
    workbench::ContributedEditorSelector luaSelector;
    luaSelector.filenamePattern = QStringLiteral("*.lua");
    editor.selector.append(luaSelector);
    editor.priority = kPriority;
    doc.customEditors.append(editor);

    // 对位 ScriptingContribution：先 validate 再 declare，失败不留半挂载。
    if (!m_registry->validate(doc, QString::fromLatin1(kOwner)))
        qWarning() << "[ScintillaEditorContribution] customEditor 声明失败";
    else
        m_registry->declare(doc, QString::fromLatin1(kOwner));

    // 光标位置项声明一次（对位 VSCode editor contribution 的全局项）。
    // statusbarPart.watch() 会补建已声明 spec，故 Starting 阶段声明也能显示。
    if (m_statusbar)
    {
        workbench::ContributedStatus cursor;
        cursor.id = QStringLiteral("editor.scintilla.cursor");
        cursor.alignment = workbench::StatusbarAlignment::RIGHT;
        cursor.entry.name = QStringLiteral("Editor Cursor Position");
        cursor.entry.text = QStringLiteral("Ln 1, Col 1");
        cursor.entry.ariaLabel = cursor.entry.text;
        m_statusbar->registerSpec(cursor);
    }

    m_provider = std::make_unique<ScintillaEditorProvider>(theme, m_statusbar);
    m_registration =
        m_registry->registerEditor(QString::fromLatin1(kViewType), m_provider.get(), QString::fromLatin1(kOwner));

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
            if (!editor)
                return QVariant(false);
            editor->revealFind(args.value(QStringLiteral("replace")).toBool());
            return QVariant(true);
        });
}

void ScintillaEditorContribution::dispose()
{
    m_findCommand.reset();
    m_wordWrapCommand.reset();
    m_registration.reset();
    m_provider.reset();
    if (m_statusbar)
        m_statusbar->unregisterSpec(QStringLiteral("editor.scintilla.cursor"));
    if (m_registry)
        m_registry->undeclare(QString::fromLatin1(kOwner));
}

} // namespace nextpilot::plotscope::scintillaeditor

namespace {

const bool g_scintillaEditorContributionRegistered = []() {
    using namespace nextpilot::plotscope;
    workbench::registerWorkbenchContribution2(
        QStringLiteral("core.scintillaEditor"),
        instantiation::SyncDescriptor<workbench::IWorkbenchContribution>([](const instantiation::ServicesAccessor &a) {
            return new scintillaeditor::ScintillaEditorContribution(a);
        }),
        workbench::LifecyclePhase::Starting);
    return true;
}();

} // namespace
