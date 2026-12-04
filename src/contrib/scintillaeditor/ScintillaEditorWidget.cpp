#include "ScintillaEditorWidget.h"

#include "ScintillaLexerFactory.h"
#include "platform/theme/common/themeService.h"

#include <QColor>
#include <QFile>

#include "SciLexer.h"
#include "Scintilla.h"

namespace nextpilot::plotscope::scintillaeditor {

namespace {

int colorToScintilla(const QColor &c) { return (c.red() << 16) | (c.green() << 8) | c.blue(); }

// 每种 lexer 的 style 编号互不相同，不能用一套 1..7 硬套。两张表按各自的
// SCE_* 命名常量建，token 名与主题服务的语义色一一对应（缺 token 走 fallback）。
struct StyleRule
{
    int style;
    const char *token;
    const char *fallback;
};

constexpr StyleRule kLuaStyles[] = {
    {SCE_LUA_COMMENT, "comment", "#6A9955"},    {SCE_LUA_COMMENTLINE, "comment", "#6A9955"},
    {SCE_LUA_COMMENTDOC, "comment", "#6A9955"}, {SCE_LUA_NUMBER, "number", "#B5CEA8"},
    {SCE_LUA_WORD, "keyword", "#569CD6"},       {SCE_LUA_STRING, "string", "#CE9178"},
    {SCE_LUA_CHARACTER, "string", "#CE9178"},   {SCE_LUA_LITERALSTRING, "string", "#CE9178"},
};

constexpr StyleRule kPythonStyles[] = {
    {SCE_P_COMMENTLINE, "comment", "#6A9955"},  {SCE_P_COMMENTBLOCK, "comment", "#6A9955"},
    {SCE_P_NUMBER, "number", "#B5CEA8"},        {SCE_P_STRING, "string", "#CE9178"},
    {SCE_P_TRIPLE, "string", "#CE9178"},        {SCE_P_TRIPLEDOUBLE, "string", "#CE9178"},
    {SCE_P_FSTRING, "string", "#CE9178"},       {SCE_P_FTRIPLE, "string", "#CE9178"},
    {SCE_P_FTRIPLEDOUBLE, "string", "#CE9178"}, {SCE_P_CHARACTER, "string", "#CE9178"},
    {SCE_P_WORD, "keyword", "#569CD6"},         {SCE_P_WORD2, "keyword", "#569CD6"},
    {SCE_P_CLASSNAME, "keyword", "#4EC9B0"},    {SCE_P_DEFNAME, "keyword", "#DCDCAA"},
};

bool isPython(const char *language) { return language != nullptr && qstrcmp(language, "python") == 0; }

} // namespace

ScintillaEditorWidget::ScintillaEditorWidget(nextpilot::plotscope::workbench::IThemeService *theme,
                                             const nextpilot::plotscope::workbench::IResourceEditorInput &ref,
                                             QWidget *parent)
    : ScintillaEditBase(parent), m_ref(ref), m_theme(theme)
{
    // UTF-8 文档；缩进用空格，符合 Lua/Python 习惯。
    send(SCI_SETCODEPAGE, SC_CP_UTF8);
    send(SCI_SETTABWIDTH, 4);
    send(SCI_SETUSETABS, 0);
    send(SCI_SETINDENT, 4);
    send(SCI_SETFOLDFLAGS, SC_FOLDFLAG_LINEBEFORE_EXPANDED | SC_FOLDFLAG_LINEAFTER_EXPANDED);

    // 行号（margin 0）+ 折叠（margin 1）。
    send(SCI_SETMARGINTYPEN, 0, SC_MARGIN_NUMBER);
    send(SCI_SETMARGINWIDTHN, 0, 42);
    send(SCI_SETMARGINTYPEN, 1, SC_MARGIN_SYMBOL);
    send(SCI_SETMARGINWIDTHN, 1, 16);
    send(SCI_SETMARGINSENSITIVEN, 1, 1);

    configureLexer();

    QFile file(m_ref.resource);
    if (file.open(QIODevice::ReadOnly))
    {
        const QByteArray content = file.readAll();
        send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>(content.constData()));
    }
    send(SCI_EMPTYUNDOBUFFER);
    send(SCI_SETSAVEPOINT);

    applyTheme();
    if (m_theme)
        m_themeConnection = m_theme->onDidChangeTheme([this](const QString &) { applyTheme(); });

    connect(this, &ScintillaEditBase::savePointChanged, this, [this](bool dirty) { markDirty(dirty); });
}

ScintillaEditorWidget::~ScintillaEditorWidget()
{
    if (m_themeConnection)
        QObject::disconnect(m_themeConnection);
}

void ScintillaEditorWidget::configureLexer()
{
    m_language = languageForPath(m_ref.resource);
    if (!m_language)
        return;
    Scintilla::ILexer5 *lexer = createLexer(m_language);
    if (!lexer)
        return;
    // SCI_SETILEXER 由 Scintilla 接管 lexer 所有权。
    send(SCI_SETILEXER, 0, reinterpret_cast<sptr_t>(lexer));
    // Lua 关键字表；Python lexer 自带默认关键字。
    if (qstrcmp(m_language, "lua") == 0)
    {
        const QByteArray keywords =
            "and break do else elseif end false for function goto if in local nil not or repeat return then true until while";
        send(SCI_SETKEYWORDS, 0, reinterpret_cast<sptr_t>(keywords.constData()));
    }
}

void ScintillaEditorWidget::applyTheme()
{
    auto colorOr = [this](const char *token, const char *fallback) -> QColor {
        QColor c = m_theme ? m_theme->color(QString::fromLatin1(token)) : QColor();
        return c.isValid() ? c : QColor(QString::fromLatin1(fallback));
    };

    const QColor fg = colorOr("editor.foreground", "#D4D4D4");
    const QColor bg = colorOr("editor.background", "#1E1E1E");
    send(SCI_STYLESETFORE, STYLE_DEFAULT, colorToScintilla(fg));
    send(SCI_STYLESETBACK, STYLE_DEFAULT, colorToScintilla(bg));
    send(SCI_STYLECLEARALL);
    send(SCI_SETMARGINBACKN, 0, colorToScintilla(bg));
    send(SCI_SETMARGINBACKN, 1, colorToScintilla(bg));
    send(SCI_SETCARETLINEVISIBLE, 1);
    send(SCI_SETCARETLINEBACK, colorToScintilla(colorOr("editor.lineHighlightBackground", "#2A2A2A")));

    const StyleRule *table = isPython(m_language) ? kPythonStyles : kLuaStyles;
    const int count = isPython(m_language) ? static_cast<int>(sizeof(kPythonStyles) / sizeof(StyleRule))
                                           : static_cast<int>(sizeof(kLuaStyles) / sizeof(StyleRule));
    for (int i = 0; i < count; ++i)
        send(SCI_STYLESETFORE, table[i].style, colorToScintilla(colorOr(table[i].token, table[i].fallback)));
}

void ScintillaEditorWidget::markDirty(bool dirty)
{
    if (m_dirty == dirty)
        return;
    m_dirty = dirty;
    if (m_dirtyCallback)
        m_dirtyCallback(dirty);
}

bool ScintillaEditorWidget::writeTo(const QString &path)
{
    sptr_t length = 0;
    length = send(SCI_GETLENGTH);
    QByteArray buffer(static_cast<int>(length) + 1, '\0');
    send(SCI_GETTEXT, static_cast<uptr_t>(length) + 1, reinterpret_cast<sptr_t>(buffer.data()));
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    // 按 SCI_GETLENGTH 的字节数显式写入，不依赖 NUL 截断（文档可能含 \0）。
    if (file.write(buffer.constData(), static_cast<qint64>(length)) != length)
        return false;
    return true;
}

bool ScintillaEditorWidget::save()
{
    if (!writeTo(m_ref.resource))
        return false;
    send(SCI_SETSAVEPOINT);
    markDirty(false);
    return true;
}

bool ScintillaEditorWidget::saveAs(const nextpilot::plotscope::workbench::IResourceEditorInput &ref)
{
    if (!writeTo(ref.resource))
        return false;
    m_ref = ref;
    m_language = languageForPath(m_ref.resource);
    send(SCI_SETSAVEPOINT);
    markDirty(false);
    return true;
}

bool ScintillaEditorWidget::dirty() const { return m_dirty; }

QByteArray ScintillaEditorWidget::content()
{
    const sptr_t length = send(SCI_GETLENGTH);
    QByteArray buffer(static_cast<int>(length), Qt::Uninitialized);
    if (length > 0)
        send(SCI_GETTEXT, static_cast<uptr_t>(length), reinterpret_cast<sptr_t>(buffer.data()));
    return buffer;
}

void ScintillaEditorWidget::applyModelText(const QByteArray &text)
{
    // SCI_SETTEXT 会改保存点；先灌文本再置保存点，避免把"载入模型"误判为脏。
    send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>(text.constData()));
    send(SCI_SETSAVEPOINT);
    markDirty(false);
}

void ScintillaEditorWidget::markSaved()
{
    send(SCI_SETSAVEPOINT);
    markDirty(false);
}

} // namespace nextpilot::plotscope::scintillaeditor
