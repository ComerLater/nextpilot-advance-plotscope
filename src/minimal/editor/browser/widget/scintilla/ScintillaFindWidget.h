#pragma once

#include <QWidget>

class QCheckBox;
class QKeyEvent;
class QLabel;
class QLineEdit;
class QToolButton;

namespace nextpilot::plotscope::scintillaeditor {

class ScintillaEditorWidget;

// 查找/替换浮层。对位 VSCode `FindWidget`（`vs/editor/contrib/find/browser/findWidget.ts`）：
// 浮在编辑器底部，不占正文布局；输入与选项留在这里，匹配/替换走 ScintillaEditorWidget
// 的 FindController 对位面（find / replaceSelection / replaceAll / matchesCount）。
// 关闭时把焦点还给编辑器。
class ScintillaFindWidget final : public QWidget
{
public:
    explicit ScintillaFindWidget(ScintillaEditorWidget *editor, QWidget *parent = nullptr);

    // 展示浮层，初始查询取编辑器当前选中文本，替换行按 withReplace 展开。
    void reveal(bool withReplace);

protected:
    void keyPressEvent(QKeyEvent *event) override;

private:
    void find(bool backwards);
    void setStatus(const QString &text, bool warn);
    int searchFlags() const;

    ScintillaEditorWidget *m_editor;
    QLineEdit *m_find = nullptr;
    QLineEdit *m_replace = nullptr;
    QLabel *m_status = nullptr;
    QCheckBox *m_caseSensitive = nullptr;
    QCheckBox *m_wholeWord = nullptr;
    QToolButton *m_previous = nullptr;
    QToolButton *m_next = nullptr;
    QToolButton *m_close = nullptr;
    QToolButton *m_toggleReplace = nullptr;
    QToolButton *m_replaceOne = nullptr;
    QToolButton *m_replaceAll = nullptr;
};

} // namespace nextpilot::plotscope::scintillaeditor
