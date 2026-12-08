#pragma once

// 对位 VSCode src/vs/workbench/contrib/debug/common/replModel.ts 的 ReplModel 与元素族。
//
// 实现范围声明（同 debugModel.h 骨架范式）：契约名/方法名逐字对齐基准；本仓无
// IDebugSession / IStackFrame / IExpression / DAP，求值由宿主调试器提供（见 repl.h），
// 故只实现基准的**输出元素模型 + 表达式输入记录 + 折叠计数 + 分组**子集，
// 不注册 evaluateExpression 等空实现。
//   ReplModel.getReplElements()        → replModel.ts:277
//   ReplModel.appendToRepl(data)       → replModel.ts:288（含 [2J 清屏序列处理）
//   ReplModel.addReplExpression(expr)  → replModel.ts:281（本仓仅记录输入，无求值后端）
//   ReplModel.removeReplExpressions()  → replModel.ts:488
//   ReplModel.startGroup/endGroup      → replModel.ts:462/468
//   ReplModel.onDidChangeElements      → replModel.ts:272（本仓 Qt 信号承载）
// C++ 承载差异：IReplElement 多态族 → ReplElementKind 枚举 + 结构；Event→Qt 信号；
//   Promise/expression children→不引入（无 IExpression）。

#include "base/common/severity.h"

#include <QObject>
#include <QString>
#include <QVector>

#include <optional>

namespace nextpilot::plotscope::workbench {

// 对位 replModel.ts 元素类型（IReplElement 的多态承载）。
enum class ReplElementKind
{
    Output,           // ReplOutputElement：appendToRepl 的输出文本
    EvaluationInput,  // ReplEvaluationInput：用户输入的表达式
    EvaluationResult, // ReplEvaluationResult：表达式结果（本仓记录占位）
    Variable,         // ReplVariableElement：无 output 字符串的变量
};

// 对位 replModel.ts IReplElementSource（source 位置，C++ 承载为字符串 uri + 行）。
struct IReplElementSource
{
    QString uri;
    int lineNumber = 0;
    int column = 0;
};

// 对位 replModel.ts INewReplElementData（appendToRepl 入参）。
struct INewReplElementData
{
    QString output;
    std::optional<QString> expression;
    foundation::Severity sev = foundation::Severity::Info;
    std::optional<IReplElementSource> source;
};

// 对位 replModel.ts IReplElement 的 C++ 结构承载（一结构 + kind 区分多态）。
struct IReplElement
{
    ReplElementKind kind = ReplElementKind::Output;
    QString id;    // 对位 getId()
    QString value; // 对位 toString() 的主文本
    foundation::Severity sev = foundation::Severity::Info;
    std::optional<IReplElementSource> source;
    std::optional<QString> expression;
    int count = 1; // 对位 ReplOutputElement.count（相同行折叠计数）
};

// 对位 replModel.ts:270 ReplModel：调试控制台元素状态的唯一源。
class ReplModel : public QObject
{
    Q_OBJECT
public:
    explicit ReplModel(QObject *parent = nullptr);

    // 对位 replModel.ts:277 getReplElements()。
    const QVector<IReplElement> &getReplElements() const { return m_elements; }

    // 对位 replModel.ts:288 appendToRepl(session, data)：输出/变量元素追加。
    // 处理 [2J ANSI 清屏序列（基准 clearAnsiSequence）：出现即清空后重来。
    void appendToRepl(const INewReplElementData &data);

    // 对位 replModel.ts:281 addReplExpression：记录输入与结果占位（本仓无求值后端）。
    void addReplExpression(const QString &expression);

    // 对位 replModel.ts:488 removeReplExpressions()：清空所有元素。
    void removeReplExpressions();

    // 对位 replModel.ts:462 startGroup / :468 endGroup。
    void startGroup(const QString &name, bool autoExpand);
    void endGroup();

Q_SIGNALS:
    // 对位 replModel.ts:272 onDidChangeElements（changedElement：undefined=全量刷新）。
    void onDidChangeElements(int changedIndex);

private:
    QString nextId();
    void appendElement(const IReplElement &element);

    QVector<IReplElement> m_elements;
    int m_nextId = 0;
    bool m_inGroup = false;
    QString m_groupName;
    bool m_groupAutoExpand = false;
};

} // namespace nextpilot::plotscope::workbench
