#pragma once

#include "workbench/common/editor/editorInput.h"

#include <QMetaObject>
#include <QPointer>
#include <QWidget>

class ScintillaEditBase;

namespace nextpilot::plotscope::workbench {
class IThemeService;
}

namespace nextpilot::plotscope::scintillaeditor {

// 基于 ScintillaEditBase 的文本编辑器控件：行号、折叠、缩进、Lua/Python 语法高亮，
// 颜色随工作台主题切换。契约形状对齐 LuaEditorWidget（save / dirty / 脏回调 / resource）。
class ScintillaEditorWidget final : public QWidget
{
public:
    ScintillaEditorWidget(nextpilot::plotscope::workbench::IThemeService *theme,
                          const nextpilot::plotscope::workbench::IResourceEditorInput &ref, QWidget *parent = nullptr);
    ~ScintillaEditorWidget() override;

    bool save();
    bool dirty() const;
    void setDirtyCallback(std::function<void(bool)> callback) { m_dirtyCallback = std::move(callback); }
    const nextpilot::plotscope::workbench::IResourceEditorInput &resource() const { return m_ref; }

private:
    void applyTheme();
    void configureLexer();
    void markDirty(bool dirty);

    nextpilot::plotscope::workbench::IResourceEditorInput m_ref;
    nextpilot::plotscope::workbench::IThemeService *m_theme = nullptr;
    QPointer<ScintillaEditBase> m_editor;
    QMetaObject::Connection m_themeConnection;
    bool m_dirty = false;
    std::function<void(bool)> m_dirtyCallback;
};

} // namespace nextpilot::plotscope::scintillaeditor
