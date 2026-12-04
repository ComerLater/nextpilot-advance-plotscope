#pragma once

#include "workbench/common/editor/editorInput.h"

#include <QHash>
#include <QPointer>

namespace nextpilot::plotscope::workbench {
class IThemeService;
}

namespace nextpilot::plotscope::scintillaeditor {

class ScintillaEditorWidget;

// 把 Scintilla 编辑器注册为文本 customEditor（priority 20，接 .py/.lua；Lua lexer 高亮）。
// 契约形状对齐 TextEditorProvider：provider 只负责创建（canOpen/createInput/createView），
// 保存与脏态下沉到 ScintillaEditorInput（对位 VSCode EditorInput.save/isDirty/onDidChangeDirty）。
class ScintillaEditorProvider final : public nextpilot::plotscope::workbench::CustomTextEditorProvider
{
public:
    explicit ScintillaEditorProvider(nextpilot::plotscope::workbench::IThemeService *theme);

    bool canOpen(const nextpilot::plotscope::workbench::IResourceEditorInput &ref) const override;
    QWidget *createEditor(const nextpilot::plotscope::workbench::IResourceEditorInput &ref, QWidget *parent) override;
    std::shared_ptr<nextpilot::plotscope::workbench::EditorInput>
    createInput(const nextpilot::plotscope::workbench::IResourceEditorInput &ref) override;
    QWidget *createView(const std::shared_ptr<nextpilot::plotscope::workbench::EditorInput> &input,
                        const nextpilot::plotscope::workbench::IResourceEditorInput &ref, QWidget *parent) override;
    bool save(const nextpilot::plotscope::workbench::IResourceEditorInput &ref) override;
    bool saveAs(const nextpilot::plotscope::workbench::IResourceEditorInput &ref) override;
    bool isDirty() const override;
    void setDirtyCallback(std::function<void(bool)> callback) override;

private:
    class ScintillaEditorInput;
    ScintillaEditorInput *inputFor(const nextpilot::plotscope::workbench::IResourceEditorInput &ref);
    void wireDirtyCallback(ScintillaEditorWidget *editor);
    void emitDirty();

    nextpilot::plotscope::workbench::IThemeService *m_theme = nullptr;
    // 资源键（resource + mime）→ 共享输入 + 视图（同资源多组视图共用一份模型）。
    QHash<QString, std::shared_ptr<nextpilot::plotscope::workbench::EditorInput>> m_inputs;
    QHash<QString, QList<QPointer<ScintillaEditorWidget>>> m_widgets;
    std::function<void(bool)> m_dirtyCallback;
};

} // namespace nextpilot::plotscope::scintillaeditor
