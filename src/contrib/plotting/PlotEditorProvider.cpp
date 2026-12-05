#include "PlotEditorProvider.h"

#include "PlotEditorWidget.h"

namespace nextpilot::plotscope::plot {

PlotEditorProvider::PlotEditorProvider(nextpilot::plotscope::workbench::IThemeService *theme) : m_theme(theme) {}

bool PlotEditorProvider::canOpen(const nextpilot::plotscope::workbench::IResourceEditorInput &ref) const
{
    return ref.resource.endsWith(QStringLiteral(".psplot"), Qt::CaseInsensitive);
}

QWidget *PlotEditorProvider::createEditor(const nextpilot::plotscope::workbench::IResourceEditorInput &ref,
                                          QWidget *parent)
{
    auto *editor = new PlotEditorWidget(m_theme, ref, parent);
    editor->setDirtyCallback([this](bool dirty) {
        if (m_dirtyCallback)
            m_dirtyCallback(dirty);
    });
    editor->setFocusCallback([this](PlotEditorWidget *focused) { m_activeEditor = focused; });
    editor->setCursorTimeCallback([this](double t) {
        if (m_cursorTimeCallback)
            m_cursorTimeCallback(t);
    });
    if (m_dataProvider)
        editor->setDataProvider(m_dataProvider);
    m_editors.insert(ref.resource, editor);
    if (!m_activeEditor)
        m_activeEditor = editor; // 首个 editor 默认激活，Ribbon 命令不至于无对象
    return editor;
}

bool PlotEditorProvider::save(const nextpilot::plotscope::workbench::IResourceEditorInput &ref)
{
    PlotEditorWidget *editor = m_editors.value(ref.resource).data();
    return editor && editor->save();
}

bool PlotEditorProvider::saveAs(const nextpilot::plotscope::workbench::IResourceEditorInput &ref)
{
    for (auto it = m_editors.begin(); it != m_editors.end(); ++it)
    {
        PlotEditorWidget *editor = it.value().data();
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

bool PlotEditorProvider::isDirty() const
{
    for (const auto &editor : m_editors)
        if (editor && editor->dirty())
            return true;
    return false;
}

bool PlotEditorProvider::readonly() const { return false; }

void PlotEditorProvider::setDirtyCallback(std::function<void(bool)> callback) { m_dirtyCallback = std::move(callback); }

} // namespace nextpilot::plotscope::plot
