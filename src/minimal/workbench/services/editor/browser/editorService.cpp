#include "editorService.h"

#include "parts/editor/editorPart.h"
#include "workbench/browser/layout.h"

#include <QMainWindow>

namespace nextpilot::plotscope::workbench {

using namespace nextpilot::plotscope::workbench;

EditorService::EditorService(IEditorResolverService &resolver, Layout *layout, EditorPart *editor, QMainWindow *window)
    : m_resolver(resolver), m_layout(layout), m_editor(editor), m_window(window)
{
}

QList<IWebviewEditor> EditorService::customEditors() const { return m_resolver.allCustomEditors(); }

QString EditorService::editorViewTypeFor(const IResourceEditorInput &ref) const
{
    return m_resolver.resolveEditor(ref);
}

CustomTextEditorProvider *EditorService::providerFor(const QString &viewType) const
{
    return m_resolver.providerFor(viewType);
}

QWidget *EditorService::openEditor(const QString &viewType, const IResourceEditorInput &ref)
{
    if (viewType.isEmpty())
        return nullptr;
    // parent = 中央区宿主；不留浮窗再 reparent。
    QWidget *parent = m_layout ? m_layout->dockHost(m_window, m_editor) : m_window;
    CustomTextEditorProvider *provider = m_resolver.providerFor(viewType);
    if (provider == nullptr || !provider->canOpen(ref))
        return nullptr;

    // 键带 viewType：输入归 provider，同一资源换 provider 不复用上一家的模型。
    const QString refKey = viewType + QLatin1Char('\n') + ref.resource + QLatin1Char('\n') + ref.mime;
    const int activeGroup = m_editor ? m_editor->activeGroupIndex() : 0;

    pruneViews(refKey);
    // 激活组已有该资源的视图：直接置前，不重复建。
    QList<QPointer<QWidget>> &views = m_viewsByRef[refKey];
    for (QPointer<QWidget> &view : views)
    {
        if (view.isNull())
            continue;
        if (m_editor && m_editor->groupIndexOfContent(view) == activeGroup)
        {
            m_editor->activateGroupOf(view);
            if (m_layout)
                m_layout->focusPanel(view);
            return view;
        }
    }

    // 资源已在别的组开着：能共享输入就按同一模型再建一份视图，否则维持"一资源一视图"。
    QWidget *elsewhere = nullptr;
    for (const QPointer<QWidget> &view : views)
        if (!view.isNull())
            elsewhere = view;
    if (elsewhere)
    {
        std::shared_ptr<EditorInput> input = m_inputByRef.value(refKey);
        if (!input)
        {
            if (m_editor)
                m_editor->activateGroupOf(elsewhere);
            if (m_layout)
                m_layout->focusPanel(elsewhere);
            return elsewhere;
        }
        QWidget *second = provider->createView(input, ref, parent);
        if (!second)
        {
            // 建视图失败：回退聚焦已有视图，保证操作总有可见结果。
            if (m_editor)
                m_editor->activateGroupOf(elsewhere);
            if (m_layout)
                m_layout->focusPanel(elsewhere);
            return elsewhere;
        }
        views.append(second);
        if (m_layout)
            m_layout->setCentralContent(second, titleFor(ref, viewType), QString(), -1, input);
        return second;
    }

    // 首次打开：支持共享时先建输入，再由输入建视图。
    std::shared_ptr<EditorInput> input = provider->createInput(ref);
    QWidget *widget = input ? provider->createView(input, ref, parent) : provider->createEditor(ref, parent);
    if (!widget)
        return nullptr;
    if (input)
        m_inputByRef.insert(refKey, input);
    if (m_layout)
        m_layout->setCentralContent(widget, titleFor(ref, viewType), QString(), -1, input);
    views.append(widget);
    return widget;
}

bool EditorService::save(const EditorInputPtr &input)
{
    // 对位 VSCode IEditorService.save：服务层只校验并转发到输入的 save（语义归 EditorInput）。
    return input && input->save();
}

bool EditorService::saveAs(const EditorInputPtr &input, const IResourceEditorInput &ref)
{
    return input && input->saveAs(ref);
}

void EditorService::pruneViews(const QString &refKey)
{
    const auto it = m_viewsByRef.find(refKey);
    if (it == m_viewsByRef.end())
        return;
    QList<QPointer<QWidget>> &views = it.value();
    for (int i = views.size() - 1; i >= 0; --i)
        if (views.at(i).isNull() || !viewIsOpen(views.at(i).data()))
            views.removeAt(i);
    if (!views.isEmpty())
        return;
    m_viewsByRef.erase(it);
    m_inputByRef.remove(refKey);
}

bool EditorService::viewIsOpen(QWidget *view) const
{
    return m_editor != nullptr && m_editor->groupIndexOfContent(view) >= 0;
}

QString EditorService::titleFor(const IResourceEditorInput &ref, const QString &viewType) const
{
    // 页签标题：ref.label（资源名）优先，空则回退声明里的 displayName。
    if (!ref.label.isEmpty())
        return ref.label;
    for (const IWebviewEditor &editor : m_resolver.allCustomEditors())
        if (editor.viewType == viewType)
            return editor.displayName;
    return QString();
}

} // namespace nextpilot::plotscope::workbench
