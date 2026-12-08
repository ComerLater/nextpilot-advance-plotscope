#include "replModel.h"

namespace nextpilot::plotscope::workbench {

namespace {
// 对位 replModel.ts:289 clearAnsiSequence = '\u001b[2J'。
const QString kClearAnsiSequence = QStringLiteral("\u001b[2J");

bool sameSource(const std::optional<IReplElementSource> &a, const std::optional<IReplElementSource> &b)
{
    if (!a && !b)
        return true;
    if (!a || !b)
        return false;
    return a->uri == b->uri && a->lineNumber == b->lineNumber && a->column == b->column;
}
} // namespace

ReplModel::ReplModel(QObject *parent) : QObject(parent) {}

QString ReplModel::nextId() { return QStringLiteral("repl-%1").arg(m_nextId++); }

void ReplModel::appendElement(const IReplElement &element)
{
    const int index = m_elements.size();
    m_elements.append(element);
    Q_EMIT onDidChangeElements(index);
}

void ReplModel::appendToRepl(const INewReplElementData &data)
{
    QString output = data.output;

    // 对位 replModel.ts:291-296：末尾出现 [2J 即清屏，之后内容保留。
    const int clearIndex = output.lastIndexOf(kClearAnsiSequence);
    if (clearIndex != -1)
    {
        removeReplExpressions();
        output = output.mid(clearIndex + kClearAnsiSequence.size());
    }

    // 对位 replModel.ts:298-305：有 expression 时优先展示为 variable/output+expression 元素。
    if (data.expression)
    {
        IReplElement element;
        element.id = nextId();
        element.kind = output.isEmpty() ? ReplElementKind::Variable : ReplElementKind::Output;
        element.value = output;
        element.sev = data.sev;
        element.source = data.source;
        element.expression = data.expression;
        appendElement(element);
        return;
    }

    // 对位 replModel.ts:310-356 的"未完成行拼接"：上一条 Output 未以换行结束且同源同级别，
    // 则合并到上一条（count 语义留给完全相同行的折叠）。
    if (!m_elements.isEmpty() && output.isEmpty() == false)
    {
        IReplElement &previous = m_elements.last();
        if (previous.kind == ReplElementKind::Output && previous.sev == data.sev &&
            sameSource(previous.source, data.source) && !previous.value.endsWith(QLatin1Char('\n')) &&
            !previous.value.endsWith(QStringLiteral("\r\n")))
        {
            previous.value += output;
            Q_EMIT onDidChangeElements(m_elements.size() - 1);
            return;
        }
        // 完全相同行折叠（对位 replModel.ts:345-350 count++）。
        if (previous.kind == ReplElementKind::Output && previous.sev == data.sev &&
            sameSource(previous.source, data.source) && previous.value == output)
        {
            ++previous.count;
            Q_EMIT onDidChangeElements(m_elements.size() - 1);
            return;
        }
    }

    IReplElement element;
    element.id = nextId();
    element.kind = ReplElementKind::Output;
    element.value = output;
    element.sev = data.sev;
    element.source = data.source;
    appendElement(element);
}

void ReplModel::addReplExpression(const QString &expression)
{
    // 对位 replModel.ts:282 输入元素 + :283-285 结果元素；本仓无求值后端，
    // 结果元素仅记录原始表达式（available 语义留待宿主调试器接入）。
    IReplElement input;
    input.id = nextId();
    input.kind = ReplElementKind::EvaluationInput;
    input.value = expression;
    input.sev = foundation::Severity::Ignore;
    appendElement(input);

    IReplElement result;
    result.id = nextId();
    result.kind = ReplElementKind::EvaluationResult;
    result.value = expression;
    result.sev = foundation::Severity::Info;
    result.expression = expression;
    appendElement(result);
}

void ReplModel::removeReplExpressions()
{
    m_elements.clear();
    Q_EMIT onDidChangeElements(-1);
}

void ReplModel::startGroup(const QString &name, bool autoExpand)
{
    m_inGroup = true;
    m_groupName = name;
    m_groupAutoExpand = autoExpand;
}

void ReplModel::endGroup()
{
    if (!m_inGroup)
        return;
    IReplElement group;
    group.id = nextId();
    group.kind = ReplElementKind::Output;
    group.value = QStringLiteral("[%1%2]").arg(m_groupName, m_groupAutoExpand ? QStringLiteral(" v") : QString());
    group.sev = foundation::Severity::Ignore;
    appendElement(group);
    m_inGroup = false;
    m_groupName.clear();
}

} // namespace nextpilot::plotscope::workbench
