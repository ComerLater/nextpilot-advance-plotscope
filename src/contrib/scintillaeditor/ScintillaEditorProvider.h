#pragma once

#include "workbench/common/editor/editorInput.h"

#include <QHash>
#include <QPointer>

namespace nextpilot::plotscope::workbench {
class IThemeService;
}

namespace nextpilot::plotscope::scintillaeditor {

class ScintillaEditorWidget;

// 把 Scintilla 编辑器注册为文本 customEditor（priority 5，只接 .py；.lua 留 Lua 编辑器）。
// 契约形状对齐 LuaEditorProvider：canOpen / createEditor / save / saveAs / readonly / 脏回调。
class ScintillaEditorProvider final : public nextpilot::plotscope::workbench::CustomTextEditorProvider
{
public:
    explicit ScintillaEditorProvider(nextpilot::plotscope::workbench::IThemeService *theme);

    bool canOpen(const nextpilot::plotscope::workbench::IResourceEditorInput &ref) const override;
    QWidget *createEditor(const nextpilot::plotscope::workbench::IResourceEditorInput &ref, QWidget *parent) override;
    bool save(const nextpilot::plotscope::workbench::IResourceEditorInput &ref) override;
    bool saveAs(const nextpilot::plotscope::workbench::IResourceEditorInput &ref) override;
    bool isDirty() const override;
    bool readonly() const override;
    void setDirtyCallback(std::function<void(bool)> callback) override;

private:
    nextpilot::plotscope::workbench::IThemeService *m_theme = nullptr;
    QHash<QString, QPointer<ScintillaEditorWidget>> m_editors;
    std::function<void(bool)> m_dirtyCallback;
};

} // namespace nextpilot::plotscope::scintillaeditor
