#include "ScintillaEditorProvider.h"

#include "ScintillaEditorWidget.h"
#include "ScintillaLexerFactory.h"

namespace nextpilot::plotscope::scintillaeditor {

ScintillaEditorProvider::ScintillaEditorProvider(nextpilot::plotscope::workbench::IThemeService *theme) : m_theme(theme)
{
}

bool ScintillaEditorProvider::canOpen(const nextpilot::plotscope::workbench::IResourceEditorInput &ref) const
{
    return languageForPath(ref.resource) != nullptr;
}

QWidget *ScintillaEditorProvider::createEditor(const nextpilot::plotscope::workbench::IResourceEditorInput &ref,
                                               QWidget *parent)
{
    auto *editor = new ScintillaEditorWidget(m_theme, ref, parent);
    editor->setDirtyCallback([this](bool dirty) {
        if (m_dirtyCallback)
            m_dirtyCallback(dirty);
    });
    m_editors.insert(ref.resource, editor);
    return editor;
}

bool ScintillaEditorProvider::save(const nextpilot::plotscope::workbench::IResourceEditorInput &ref)
{
    ScintillaEditorWidget *editor = nullptr;
    editor = m_editors.value(ref.resource).data();
    return editor && editor->save();
}

bool ScintillaEditorProvider::saveAs(const nextpilot::plotscope::workbench::IResourceEditorInput &ref)
{
    // ref.resource 为另存目标路径；来源取当前唯一打开且脏的控件（工作台暂未传来源）。
    for (auto it = m_editors.begin(); it != m_editors.end(); ++it)
    {
        ScintillaEditorWidget *editor = it.value().data();
        if (!editor)
            continue;
        const QString oldKey = it.key();
        if (!editor->saveAs(ref))
            continue;
        if (ref.resource != oldKey)
        {
            m_editors.remove(oldKey);
            m_editors.insert(ref.resource, editor);
        }
        return true;
    }
    return false;
}

bool ScintillaEditorProvider::isDirty() const
{
    for (const auto &editor : m_editors)
        if (editor && editor->dirty())
            return true;
    return false;
}

bool ScintillaEditorProvider::readonly() const { return false; }

void ScintillaEditorProvider::setDirtyCallback(std::function<void(bool)> callback)
{
    m_dirtyCallback = std::move(callback);
}

} // namespace nextpilot::plotscope::scintillaeditor
