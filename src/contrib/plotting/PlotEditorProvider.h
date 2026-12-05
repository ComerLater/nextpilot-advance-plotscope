#pragma once

#include "workbench/common/editor/editorInput.h"
#include "PlotEditorWidget.h" // DataProvider 嵌套类型

#include <QHash>
#include <QPointer>

namespace nextpilot::plotscope::workbench {
class IThemeService;
}

namespace nextpilot::plotscope::plot {

class PlotEditorWidget;

// 绘图页作为 customEditor provider：契约形状对齐 ScintillaEditorProvider / ProtocolEditorProvider。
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
    // 游标时间上报（供状态栏项显示）；每个新建 editor 都挂上该回调。
    void setCursorTimeCallback(std::function<void(double)> callback) { m_cursorTimeCallback = std::move(callback); }
    // 数据注入点：宿主按 datasetOrigin + table.column 提供通道；每个新建 editor 都挂上。
    void setDataProvider(PlotEditorWidget::DataProvider provider) { m_dataProvider = std::move(provider); }

private:
    nextpilot::plotscope::workbench::IThemeService *m_theme = nullptr;
    QHash<QString, QPointer<PlotEditorWidget>> m_editors;
    QPointer<PlotEditorWidget> m_activeEditor;
    std::function<void(bool)> m_dirtyCallback;
    std::function<void(double)> m_cursorTimeCallback;
    PlotEditorWidget::DataProvider m_dataProvider;
};

} // namespace nextpilot::plotscope::plot
