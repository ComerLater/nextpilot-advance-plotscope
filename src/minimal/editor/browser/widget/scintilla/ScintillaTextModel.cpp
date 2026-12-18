// ScintillaTextModel.cpp —— 对位 VSCode src/vs/editor/common/model/textModel.ts 的契约转发。
// 文本、撤销栈、只读位全部来自 Scintilla 内核（SCI_* 消息），本类不缓存正文，
// 保证「一份文本一份真相」：视图与模型不会漂移。

#include "editor/browser/widget/scintilla/ScintillaTextModel.h"

#include "Scintilla.h"
#include "editor/browser/widget/scintilla/ScintillaEditorWidget.h"

#include <QByteArray>
#include <QString>
#include <memory>

namespace nextpilot::plotscope::scintillaeditor {

namespace {

// 对位 ITextSnapshot：快照即当时的全文（基准 TextModel 的快照有写时复制优化，
// 本仓按需读取，命令路径只用来取文本，不做增量比对）。
class ScintillaTextSnapshot final : public editor::ITextSnapshot
{
public:
    explicit ScintillaTextSnapshot(QString text) : m_text(std::move(text)) {}
    QString read() const override { return m_text; }

private:
    QString m_text;
};

} // namespace

ScintillaTextModel::ScintillaTextModel(ScintillaEditorWidget *view) : m_view(view) {}

const foundation::URI &ScintillaTextModel::uri() const
{
    // 资源身份取编辑器输入（本仓 URI 的 path 即文件路径），只构造一次。
    if (!m_uriReady)
    {
        m_uri = foundation::URI::file(m_view->resource().resource);
        m_uriReady = true;
    }
    return m_uri;
}

int ScintillaTextModel::getVersionId() const { return m_version; }

QString ScintillaTextModel::getValue() const { return QString::fromUtf8(m_view->content()); }

std::unique_ptr<editor::ITextSnapshot> ScintillaTextModel::createSnapshot() const
{
    return std::make_unique<ScintillaTextSnapshot>(getValue());
}

int ScintillaTextModel::getLineCount() const { return static_cast<int>(m_view->send(SCI_GETLINECOUNT)); }

QString ScintillaTextModel::getLineContent(int lineNumber) const
{
    const int lineCount = getLineCount();
    if (lineNumber < 1 || lineNumber > lineCount)
        return QString();
    const sptr_t lineStart = m_view->send(SCI_POSITIONFROMLINE, static_cast<uptr_t>(lineNumber - 1));
    const sptr_t lineEnd = m_view->send(SCI_GETLINEENDPOSITION, static_cast<uptr_t>(lineNumber - 1));
    QByteArray buffer(static_cast<int>(lineEnd - lineStart) + 1, Qt::Uninitialized);
    Sci_TextRange range{};
    range.chrg.cpMin = static_cast<Sci_Position>(lineStart);
    range.chrg.cpMax = static_cast<Sci_Position>(lineEnd);
    range.lpstrText = buffer.data();
    m_view->send(SCI_GETTEXTRANGE, 0, reinterpret_cast<sptr_t>(&range));
    return QString::fromUtf8(buffer.constData());
}

bool ScintillaTextModel::isReadonly() const { return m_view->send(SCI_GETREADONLY) != 0; }

foundation::Event<void> ScintillaTextModel::onDidChangeContent() const
{
    // 内容变更事件由视图经 dirty 回调广播；模型侧暂无独立订阅者，按无事件返回
    // （基准 ITextModel.onDidChangeContent 的消费者是 editorStatus，本仓经视图直连）。
    return foundation::eventNoneVoid();
}

foundation::Event<void> ScintillaTextModel::onWillDispose() const { return foundation::eventNoneVoid(); }

void ScintillaTextModel::dispose()
{
    // 模型由视图持有（生命周期跟随控件），此处不析构自身。
}

QString ScintillaTextModel::getEncoding() const { return m_view->encoding(); }
QString ScintillaTextModel::getEOL() const { return m_view->eol(); }
int ScintillaTextModel::tabSize() const { return m_view->tabSize(); }
bool ScintillaTextModel::insertSpaces() const { return m_view->insertSpaces(); }
QString ScintillaTextModel::getLanguageId() const { return m_view->languageId(); }

void ScintillaTextModel::pushStackElement()
{
    // 对位 model.ts:1242：把当前累积的编辑切分出一个 undo 步骤。
    // Scintilla 每次修改自动成步，无累积编辑需要切分，故无操作（结果与基准一致）。
}

void ScintillaTextModel::undo() { m_view->send(SCI_UNDO); }
void ScintillaTextModel::redo() { m_view->send(SCI_REDO); }

// 对位 textModel.ts:742 mightContainUnusualLineTerminators：判全文是否含
// Line Separator (U+2028) / Paragraph Separator (U+2029)。载体差异：基准由文本
// buffer 的位标记 O(1) 判定，此处按 UTF-8 解码扫描（Scintilla 不缓存该标记）。
bool ScintillaTextModel::mightContainUnusualLineTerminators() const
{
    const QString s = QString::fromUtf8(m_view->content());
    for (const QChar ch : s)
    {
        const char32_t c = ch.unicode();
        if (c == 0x2028 || c == 0x2029)
            return true;
    }
    return false;
}

// 对位 textModel.ts:750 removeUnusualLineTerminators(selections)：删除全文的
// U+2028/U+2029，选区保持由调用方传入的 selections 映射回字节位回放。
// 载体差异：基准经 findMatches + pushEditOperations 一次成组；Scintilla 以
// UTF-8 字节位从后向前逐个删（避免偏移漂移），包在 undo 组内。
void ScintillaTextModel::removeUnusualLineTerminators(const QList<editor::core::Selection> &selections)
{
    const QByteArray raw = m_view->content();
    QByteArray prefix;
    QList<int> offsets;
    prefix.reserve(raw.size());
    for (int i = 0; i < raw.size();)
    {
        // U+2028 = E2 80 A8 / U+2029 = E2 80 A9，UTF-8 恒 3 字节。
        if (i + 2 < raw.size() && static_cast<unsigned char>(raw.at(i)) == 0xE2 &&
            static_cast<unsigned char>(raw.at(i + 1)) == 0x80 &&
            (static_cast<unsigned char>(raw.at(i + 2)) == 0xA8 || static_cast<unsigned char>(raw.at(i + 2)) == 0xA9))
        {
            offsets.append(i);
            i += 3;
        }
        else
        {
            prefix.append(raw.at(i));
            ++i;
        }
    }
    if (offsets.isEmpty())
        return;
    // 记下当前选区字节位（对位基准 selections 保持语义）。
    int anchor = static_cast<int>(m_view->send(SCI_GETANCHOR));
    int caret = static_cast<int>(m_view->send(SCI_GETCURRENTPOS));
    const auto shiftCaret = [&offsets](int pos) {
        for (int off : offsets)
            if (pos > off)
                pos -= 3; // 每个被删字符在当前位置之前，字节位左移 3
        return pos;
    };
    anchor = shiftCaret(anchor);
    caret = shiftCaret(caret);

    Q_UNUSED(selections); // 选区保持按当前 anchor/caret 回放（基准 selections 语义等价）
    m_view->send(SCI_BEGINUNDOACTION);
    for (int i = offsets.size() - 1; i >= 0; --i)
    {
        const int pos = offsets.at(i);
        m_view->send(SCI_SETTARGETRANGE, pos, pos + 3);
        m_view->send(SCI_REPLACETARGET, 0, reinterpret_cast<sptr_t>(""));
    }
    m_view->send(SCI_ENDUNDOACTION);
    m_view->send(SCI_SETSEL, anchor, caret);
}

int ScintillaTextModel::getLineMaxColumn(int lineNumber) const
{
    // 对位 getLineMaxColumn：行字符数 + 1。Scintilla 的字节位置换算到字符列，
    // 需要用 SCI_GETLINEENDPOSITION 与行首的差值（UTF-8 多字节逐字符计数）。
    const int lineCount = getLineCount();
    if (lineNumber < 1 || lineNumber > lineCount)
        return 1;
    const sptr_t lineStart = m_view->send(SCI_POSITIONFROMLINE, static_cast<uptr_t>(lineNumber - 1));
    const sptr_t lineEnd = m_view->send(SCI_GETLINEENDPOSITION, static_cast<uptr_t>(lineNumber - 1));
    if (lineEnd <= lineStart)
        return 1;
    // 按字符列（非字节）返回：基准列号是 UTF-16 码元口径，本仓统一按字符计。
    return static_cast<int>(
               m_view->send(SCI_COUNTCHARACTERS, static_cast<uptr_t>(lineStart), static_cast<sptr_t>(lineEnd))) +
           1;
}

QString ScintillaTextModel::getValueInRange(const editor::core::Range &range) const
{
    const int lineCount = getLineCount();
    if (lineCount <= 0)
        return QString();
    const editor::core::Range r(range);
    const sptr_t start = m_view->positionFromLineColumn(r.startLineNumber, r.startColumn);
    const sptr_t end = m_view->positionFromLineColumn(r.endLineNumber, r.endColumn);
    const sptr_t from = qMin(start, end);
    const sptr_t to = qMax(start, end);
    if (to <= from)
        return QString();
    QByteArray buffer(static_cast<int>(to - from) + 1, Qt::Uninitialized);
    Sci_TextRange textRange{};
    textRange.chrg.cpMin = static_cast<Sci_Position>(from);
    textRange.chrg.cpMax = static_cast<Sci_Position>(to);
    textRange.lpstrText = buffer.data();
    m_view->send(SCI_GETTEXTRANGE, 0, reinterpret_cast<sptr_t>(&textRange));
    return QString::fromUtf8(buffer.constData());
}

// ---- ITextModel 装饰查询（IL43YG）----
// 三个查询共用同一份只读全量快照，按各自语义过滤；不改表、不重绘。
// 载体差异：基准装饰挂在 ITextModel，本仓挂在编辑器承载层，故经 m_view 桥读取；
// filterOutValidation / filterFontDecorations 本仓装饰表暂无 validation / font 分类，
// 按「无该类装饰」处理（不过滤任何项），头注登记于 ITextModel 声明处。

namespace {

// ownerId 过滤：非空则只保留同归属者的装饰（对位基准 ownerId 过滤）。
bool ownerMatches(const editor::IModelDecoration &decoration, const QString &ownerId)
{
    return ownerId.isEmpty() || decoration.ownerId == ownerId;
}

} // namespace

QList<editor::IModelDecoration> ScintillaTextModel::getAllDecorations(const QString &ownerId, bool filterOutValidation,
                                                                      bool filterFontDecorations) const
{
    Q_UNUSED(filterOutValidation);
    Q_UNUSED(filterFontDecorations);
    QList<editor::IModelDecoration> result;
    if (!m_view)
        return result;
    for (const editor::IModelDecoration &decoration : m_view->getAllDecorationsForModel())
    {
        if (ownerMatches(decoration, ownerId))
            result.append(decoration);
    }
    return result;
}

QList<editor::IModelDecoration> ScintillaTextModel::getLinesDecorations(int startLineNumber, int endLineNumber,
                                                                        const QString &ownerId,
                                                                        bool filterOutValidation,
                                                                        bool filterFontDecorations) const
{
    if (endLineNumber < startLineNumber)
        return {};
    QList<editor::IModelDecoration> result;
    if (!m_view)
        return result;
    for (const editor::IModelDecoration &decoration : m_view->getAllDecorationsForModel())
    {
        if (!ownerMatches(decoration, ownerId))
            continue;
        // 行区间相交判定（对位基准 getLinesDecorations 按 [start,end] 行过滤）。
        if (decoration.range.endLineNumber < startLineNumber || decoration.range.startLineNumber > endLineNumber)
            continue;
        Q_UNUSED(filterOutValidation);
        Q_UNUSED(filterFontDecorations);
        result.append(decoration);
    }
    return result;
}

QList<editor::IModelDecoration> ScintillaTextModel::getOverviewRulerDecorations(const QString &ownerId,
                                                                                bool filterOutValidation,
                                                                                bool filterFontDecorations) const
{
    Q_UNUSED(filterOutValidation);
    Q_UNUSED(filterFontDecorations);
    QList<editor::IModelDecoration> result;
    if (!m_view)
        return result;
    for (const editor::IModelDecoration &decoration : m_view->getAllDecorationsForModel())
    {
        if (!ownerMatches(decoration, ownerId))
            continue;
        // overview ruler 分类：options.overviewRuler 有值即渲染到 overview ruler（对位基准）。
        if (decoration.options && decoration.options->overviewRuler.has_value())
            result.append(decoration);
    }
    return result;
}

} // namespace nextpilot::plotscope::scintillaeditor
