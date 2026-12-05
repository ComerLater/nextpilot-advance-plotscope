#pragma once

#include "workbench/common/editor/editorInput.h"

#include <QHash>
#include <QPointer>

namespace nextpilot::plotscope::workbench {
class IThemeService;
}

namespace nextpilot::plotscope::plot {

class PlotEditorWidget;

// 绘图页作为 customEditor provider：契约形状对齐 LuaEditorProvider / ProtocolEditorProvider。
// 只接管 *.psplot，保存/脏标记/另存/只读四语义由 widget 实现。
class PlotEditorProvider final : public nextpilot::plotscope::workbench::CustomTextEditorProvider
{
public:
    explicit PlotEditorProvider(nextpilot::plotscope::workbench::IThemeService *theme);

    bool canOpen(const nextpilot::plotscope::workbench::IResourceEditorInput &ref) const override;
    QWidget *createEditor(const nextpilot::plotscope::workbench::IResourceEditorInput &ref, QWidget *parent) override;
    bool save(const nextpilot::plotscope::workbench::IResourceEditorInput &ref) override;
    bool saveAs(const nextpilot::plotscope::workbench::IResourceEditorInput &ref) override;
    bool isDirty() const override;
    bool readonly() const override;
    void setDirtyCallback(std::function<void(bool)> callback) override;

    // Ribbon 命令作用于当前激活的绘图页：widget 获焦时回调记录。
    PlotEditorWidget *activeEditor() const { return m_activeEditor.data(); }

private:
    nextpilot::plotscope::workbench::IThemeService *m_theme = nullptr;
    QHash<QString, QPointer<PlotEditorWidget>> m_editors;
    QPointer<PlotEditorWidget> m_activeEditor;
    std::function<void(bool)> m_dirtyCallback;
};

} // namespace nextpilot::plotscope::plot
