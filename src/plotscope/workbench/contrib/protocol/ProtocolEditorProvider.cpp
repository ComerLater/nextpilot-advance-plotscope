#include "ProtocolEditorProvider.h"

#include "ProtocolEditorWidget.h"

#include <QApplication>

namespace nextpilot::plotscope::protocol {

ProtocolEditorProvider::ProtocolEditorProvider(nextpilot::plotscope::workbench::IThemeService *theme,
                                               nextpilot::plotscope::dialogs::IFileDialogService *fileDialogs,
                                               nextpilot::plotscope::dialogs::IDialogService *dialogService)
    : m_theme(theme), m_fileDialogs(fileDialogs), m_dialogService(dialogService)
{
}

bool ProtocolEditorProvider::canOpen(const nextpilot::plotscope::workbench::IResourceEditorInput &ref) const
{
    // 依 editorInput.h 契约：canOpen 不是选型依据（选型看 selector），不做后缀过滤。
    Q_UNUSED(ref);
    return true;
}

QWidget *ProtocolEditorProvider::createEditor(const nextpilot::plotscope::workbench::IResourceEditorInput &ref,
                                              QWidget *parent)
{
    auto *editor = new ProtocolEditorWidget(m_theme, ref, parent, m_fileDialogs, m_dialogService);
    editor->setDirtyCallback([this](bool dirty) {
        if (m_dirtyCallback)
            m_dirtyCallback(dirty);
    });
    m_editors.insert(ref.resource, editor);
    return editor;
}

bool ProtocolEditorProvider::save(const nextpilot::plotscope::workbench::IResourceEditorInput &ref)
{
    ProtocolEditorWidget *editor = m_editors.value(ref.resource).data();
    return editor && editor->save();
}

bool ProtocolEditorProvider::saveAs(const nextpilot::plotscope::workbench::IResourceEditorInput &ref)
{
    // 兼容口：工作台主路径走 EditorService.saveAs → EditorInput.saveAs。
    // 只作用于焦点所在（或唯一打开的）协议页，避免误写无关文档。
    ProtocolEditorWidget *target = nullptr;
    QString oldKey;
    QWidget *focus = QApplication::focusWidget();
    for (auto it = m_editors.constBegin(); it != m_editors.constEnd(); ++it)
    {
        ProtocolEditorWidget *editor = it.value().data();
        if (!editor)
            continue;
        if (focus && (editor == focus || editor->isAncestorOf(focus)))
        {
            target = editor;
            oldKey = it.key();
            break;
        }
    }
    if (!target && m_editors.size() == 1)
    {
        const auto it = m_editors.constBegin();
        target = it.value().data();
        oldKey = it.key();
    }
    if (!target || !target->saveAs(ref))
        return false;
    if (oldKey != ref.resource)
    {
        m_editors.remove(oldKey);
        m_editors.insert(ref.resource, target);
    }
    return true;
}

bool ProtocolEditorProvider::isDirty() const
{
    for (const auto &editor : m_editors)
        if (editor && editor->dirty())
            return true;
    return false;
}

bool ProtocolEditorProvider::readonly() const { return false; }

void ProtocolEditorProvider::setDirtyCallback(std::function<void(bool)> callback)
{
    m_dirtyCallback = std::move(callback);
}

} // namespace nextpilot::plotscope::protocol
