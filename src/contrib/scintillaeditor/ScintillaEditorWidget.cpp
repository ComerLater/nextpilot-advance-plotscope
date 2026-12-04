#include "ScintillaEditorWidget.h"

#include "ScintillaLexerFactory.h"
#include "ScintillaEditBase.h"
#include "platform/theme/common/themeService.h"

#include <QColor>
#include <QFile>
#include <QVBoxLayout>

#include "Scintilla.h"

namespace nextpilot::plotscope::scintillaeditor {

namespace {
// Scintilla 通知码（对位 include/Scintilla.h 的 SCN_*）。
constexpr int kNotifySavePointReached = 5;
constexpr int kNotifySavePointLeft = 6;

int colorToScintilla(const QColor &c) { return (c.red() << 16) | (c.green() << 8) | c.blue(); }
} // namespace

ScintillaEditorWidget::ScintillaEditorWidget(nextpilot::plotscope::workbench::IThemeService *theme,
                                             const nextpilot::plotscope::workbench::IResourceEditorInput &ref,
                                             QWidget *parent)
    : QWidget(parent), m_ref(ref), m_theme(theme)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    m_editor = new ScintillaEditBase(this);
    layout->addWidget(m_editor);

    // UTF-8 文档；关闭自动换行之外的行为交给 Scintilla 默认。
    m_editor->send(SCI_SETCODEPAGE, SC_CP_UTF8);
    m_editor->send(SCI_SETTABWIDTH, 4);
    m_editor->send(SCI_SETUSETABS, 0); // 用空格缩进，符合 Lua/Python 习惯
    m_editor->send(SCI_SETINDENT, 4);
    m_editor->send(SCI_SETFOLDFLAGS, SC_FOLDFLAG_LINEBEFORE_EXPANDED | SC_FOLDFLAG_LINEAFTER_EXPANDED);

    // 行号（margin 0）+ 折叠（margin 1）。
    m_editor->send(SCI_SETMARGINTYPEN, 0, SC_MARGIN_NUMBER);
    m_editor->send(SCI_SETMARGINWIDTHN, 0, 42);
    m_editor->send(SCI_SETMARGINTYPEN, 1, SC_MARGIN_SYMBOL);
    m_editor->send(SCI_SETMARGINWIDTHN, 1, 16);
    m_editor->send(SCI_SETMARGINSENSITIVEN, 1, 1);

    configureLexer();

    QFile file(m_ref.resource);
    if (file.open(QIODevice::ReadOnly))
    {
        const QByteArray content = file.readAll();
        m_editor->send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>(content.constData()));
    }
    m_editor->send(SCI_EMPTYUNDOBUFFER);
    m_editor->send(SCI_SETSAVEPOINT);

    applyTheme();
    if (m_theme)
        m_themeConnection = m_theme->onDidChangeTheme([this](const QString &) { applyTheme(); });

    connect(m_editor, &ScintillaEditBase::savePointChanged, this, [this](bool dirty) { markDirty(dirty); });
    // savePointChanged 跟随 Scintilla 的 savepoint 语义；首次 load 已置 savepoint，
    // 之后每次编辑会先左 savepoint（dirty=true）。这里只在前一次为 false 时上报一次。
}

ScintillaEditorWidget::~ScintillaEditorWidget()
{
    if (m_themeConnection)
        QObject::disconnect(m_themeConnection);
}

void ScintillaEditorWidget::configureLexer()
{
    const char *language = nullptr;
    language = languageForPath(m_ref.resource);
    if (!language)
        return;
    Scintilla::ILexer5 *lexer = nullptr;
    lexer = createLexer(language);
    if (!lexer)
        return;
    // SCI_SETILEXER 由 Scintilla 接管 lexer 所有权。
    m_editor->send(SCI_SETILEXER, 0, reinterpret_cast<sptr_t>(lexer));
    // Lua 关键字表；Python 由 lexer 自带默认关键字，无需注入也能着色字符串/注释/数字。
    if (language == QStringLiteral("lua"))
    {
        const QByteArray keywords =
            "and break do else elseif end false for function goto if in local nil not or repeat return then true until while";
        m_editor->send(SCI_SETKEYWORDS, 0, reinterpret_cast<sptr_t>(keywords.constData()));
    }
}

void ScintillaEditorWidget::applyTheme()
{
    if (!m_editor)
        return;
    auto colorOr = [this](const char *token, const char *fallback) -> QColor {
        QColor c = m_theme ? m_theme->color(QString::fromLatin1(token)) : QColor();
        return c.isValid() ? c : QColor(QString::fromLatin1(fallback));
    };

    const QColor fg = colorOr("editor.foreground", "#D4D4D4");
    const QColor bg = colorOr("editor.background", "#1E1E1E");
    m_editor->send(SCI_STYLESETFORE, STYLE_DEFAULT, colorToScintilla(fg));
    m_editor->send(SCI_STYLESETBACK, STYLE_DEFAULT, colorToScintilla(bg));
    m_editor->send(SCI_STYLECLEARALL);
    m_editor->send(SCI_SETMARGINBACKN, 0, colorToScintilla(bg));
    m_editor->send(SCI_SETMARGINBACKN, 1, colorToScintilla(bg));
    m_editor->send(SCI_SETCARETLINEVISIBLE, 1);
    m_editor->send(SCI_SETCARETLINEBACK, colorToScintilla(colorOr("editor.lineHighlightBackground", "#2A2A2A")));

    // Lua / Python 的公共 style id 语义一致：注释、字符串、数字、关键字走同一组 token。
    const QColor comment = colorOr("comment", "#6A9955");
    const QColor string = colorOr("string", "#CE9178");
    const QColor number = colorOr("number", "#B5CEA8");
    const QColor keyword = colorOr("keyword", "#569CD6");
    for (int style : {1, 2, 3}) // 两种 lexer 的 comment 段
        m_editor->send(SCI_STYLESETFORE, style, colorToScintilla(comment));
    m_editor->send(SCI_STYLESETFORE, 4, colorToScintilla(number));
    for (int style : {5, 6, 7}) // keyword / string / char
        m_editor->send(SCI_STYLESETFORE, style, colorToScintilla(style == 5 ? keyword : string));
}

void ScintillaEditorWidget::markDirty(bool dirty)
{
    if (m_dirty == dirty)
        return;
    m_dirty = dirty;
    if (m_dirtyCallback)
        m_dirtyCallback(dirty);
}

bool ScintillaEditorWidget::save()
{
    if (!m_editor)
        return false;
    sptr_t length = 0;
    length = m_editor->send(SCI_GETLENGTH);
    QByteArray buffer(static_cast<int>(length) + 1, '\0');
    m_editor->send(SCI_GETTEXT, static_cast<uptr_t>(length) + 1, reinterpret_cast<sptr_t>(buffer.data()));
    QFile file(m_ref.resource);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    if (file.write(buffer.constData()) < 0)
        return false;
    m_editor->send(SCI_SETSAVEPOINT);
    markDirty(false);
    return true;
}

bool ScintillaEditorWidget::dirty() const { return m_dirty; }

} // namespace nextpilot::plotscope::scintillaeditor
