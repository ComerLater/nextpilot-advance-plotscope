#include "workbench/common/editor/editorGroupModel.h"

#include <algorithm>

namespace nextpilot::plotscope::workbench {
namespace {

// 基准 editorGroupModel.ts:187 static IDS，跨实例递增。
GroupIdentifier g_nextId = 0;

EditorInputPtr findIn(const std::vector<EditorInputPtr> &editors, int index)
{
    if (index < 0 || index >= int(editors.size()))
        return nullptr;
    return editors[size_t(index)];
}

int indexIn(const std::vector<EditorInputPtr> &editors, const EditorInputPtr &candidate)
{
    for (int i = 0; i < int(editors.size()); ++i)
        if (editors[size_t(i)] == candidate)
            return i;
    return -1;
}

void removeAt(std::vector<EditorInputPtr> &editors, int index)
{
    if (index < 0 || index >= int(editors.size()))
        return;
    editors.erase(editors.begin() + index);
}

} // namespace

GroupIdentifier EditorGroupModel::nextId() { return g_nextId++; }

EditorGroupModel::EditorGroupModel(std::optional<ISerializedEditorGroupModel> serialized,
                                   std::optional<GroupIdentifier> forcedId, EditorSerializeFn serialize,
                                   EditorDeserializeFn deserialize)
    : m_serialize(std::move(serialize)), m_deserialize(std::move(deserialize))
{
    if (forcedId.has_value())
    {
        m_id = *forcedId;
        g_nextId = std::max(g_nextId, m_id + 1);
    }
    else if (serialized.has_value())
    {
        m_id = this->deserialize(*serialized);
    }
    else
    {
        m_id = nextId();
    }
}

EditorGroupModel::~EditorGroupModel() = default;

void EditorGroupModel::setSerializers(EditorSerializeFn serialize, EditorDeserializeFn deserialize)
{
    m_serialize = std::move(serialize);
    m_deserialize = std::move(deserialize);
}

std::unique_ptr<base::IDisposable>
EditorGroupModel::onDidModelChange(std::function<void(const IGroupModelChangeEvent &)> listener)
{
    auto wrapped = std::make_shared<Listener>(Listener{std::move(listener), true});
    m_listeners.push_back(wrapped);
    return base::toDisposable([weak = std::weak_ptr<Listener>(wrapped)]() {
        if (auto strong = weak.lock())
            strong->alive = false;
    });
}

void EditorGroupModel::fire(const IGroupModelChangeEvent &event)
{
    // 拷贝快照：回调里可能增删 listener（dispose / 再注册）。
    auto snapshot = m_listeners;
    for (const auto &listener : snapshot)
        if (listener && listener->alive && listener->fn)
            listener->fn(event);
}

// ---- IReadonlyEditorGroupModel ----

EditorInputPtr EditorGroupModel::activeEditor() const
{
    // 基准：active = selection[0] ?? null。
    return m_selection.empty() ? nullptr : m_selection.front();
}

std::vector<EditorInputPtr> EditorGroupModel::selectedEditors() const
{
    // 基准：editors.filter(isSelected)，按 editors 顺序返回。
    std::vector<EditorInputPtr> result;
    for (const auto &editor : m_editors)
        if (doIsSelected(editor))
            result.push_back(editor);
    return result;
}

std::vector<EditorInputPtr> EditorGroupModel::getEditors(EditorsOrder order, bool excludeSticky) const
{
    const std::vector<EditorInputPtr> &source = order == EditorsOrder::MostRecentlyActive ? m_mru : m_editors;

    if (!excludeSticky)
        return source;

    if (order == EditorsOrder::MostRecentlyActive)
    {
        std::vector<EditorInputPtr> result;
        for (const auto &editor : source)
            if (!isSticky(editor))
                result.push_back(editor);
        return result;
    }
    // Sequential：sticky 在前，从 sticky+1 起切；无 sticky（m_sticky<0）时返回全部。
    if (m_sticky < 0)
        return source;
    const int start = m_sticky + 1;
    return std::vector<EditorInputPtr>(source.begin() + start, source.end());
}

EditorInputPtr EditorGroupModel::getEditorByIndex(int index) const { return findIn(m_editors, index); }

int EditorGroupModel::indexOf(const EditorInputPtr &candidate, const std::vector<EditorInputPtr> *editors,
                              const IMatchEditorOptions &options) const
{
    if (!candidate)
        return -1;
    const std::vector<EditorInputPtr> &list = editors ? *editors : m_editors;
    for (int i = 0; i < int(list.size()); ++i)
        if (matches(list[size_t(i)], candidate, options))
            return i;
    return -1;
}

bool EditorGroupModel::isActive(const EditorInputPtr &candidate) const { return matches(activeEditor(), candidate); }

bool EditorGroupModel::isPinned(const EditorInputPtr &candidate) const
{
    // 基准 isPinned：!matches(preview, editor)。
    return !matches(m_preview, candidate);
}

bool EditorGroupModel::isSticky(const EditorInputPtr &candidate) const { return isSticky(indexOf(candidate)); }

bool EditorGroupModel::isSticky(int index) const
{
    if (m_sticky < 0 || index < 0)
        return false;
    return index <= m_sticky;
}

bool EditorGroupModel::isTransient(const EditorInputPtr &candidate) const
{
    if (m_transient.empty())
        return false;
    const EditorInputPtr editor = findEditor(candidate) ? findEditor(candidate)->first : nullptr;
    return editor && std::find(m_transient.begin(), m_transient.end(), editor) != m_transient.end();
}

bool EditorGroupModel::isSelected(const EditorInputPtr &candidate) const
{
    const EditorInputPtr editor = findEditor(candidate) ? findEditor(candidate)->first : nullptr;
    return editor && doIsSelected(editor);
}

bool EditorGroupModel::isFirst(const EditorInputPtr &candidate) const
{
    return matches(findIn(m_editors, 0), candidate);
}

bool EditorGroupModel::isLast(const EditorInputPtr &candidate) const
{
    return matches(findIn(m_editors, int(m_editors.size()) - 1), candidate);
}

std::optional<std::pair<EditorInputPtr, int>> EditorGroupModel::findEditor(const EditorInputPtr &candidate,
                                                                           const IMatchEditorOptions &options) const
{
    const int index = indexOf(candidate, nullptr, options);
    if (index < 0)
        return std::nullopt;
    return std::make_pair(m_editors[size_t(index)], index);
}

bool EditorGroupModel::contains(const EditorInputPtr &candidate, const IMatchEditorOptions &options) const
{
    return indexOf(candidate, nullptr, options) != -1;
}

bool EditorGroupModel::matches(const EditorInputPtr &editor, const EditorInputPtr &candidate,
                               const IMatchEditorOptions &options) const
{
    if (!editor || !candidate)
        return false;
    // strictEquals：只认指针相等（对位 options.strictEquals 的语义）。
    if (options.strictEquals)
        return editor == candidate;
    // 基准：strictEquals || editor.matches(candidate)。本仓 EditorInput 的同一性是资源身份。
    return editor == candidate || editor->resource() == candidate->resource();
}

// ---- helpers ----

void EditorGroupModel::splice(int index, bool del, const EditorInputPtr &editor)
{
    const EditorInputPtr editorToDeleteOrReplace = findIn(m_editors, index);

    // sticky 修正：删除 sticky 区内的编辑器时 sticky--。
    if (del && index <= m_sticky && m_sticky >= 0)
        --m_sticky;

    if (editor)
    {
        if (del)
            m_editors[size_t(index)] = editor;
        else
            m_editors.insert(m_editors.begin() + index, editor);
    }
    else if (del)
    {
        removeAt(m_editors, index);
    }

    // MRU 同步（对位基准 splice 的 MRU 段）。
    if (!del && editor)
    {
        if (m_mru.empty())
            m_mru.push_back(editor);
        else
            m_mru.insert(m_mru.begin() + 1, editor);
    }
    else
    {
        const int indexInMru = indexIn(m_mru, editorToDeleteOrReplace);
        if (del && !editor)
        {
            if (indexInMru >= 0)
                removeAt(m_mru, indexInMru);
        }
        else if (del && editor)
        {
            if (indexInMru >= 0)
                m_mru[size_t(indexInMru)] = editor;
        }
    }
}

void EditorGroupModel::doSetTransient(const EditorInputPtr &editor, int editorIndex, bool transient)
{
    const bool has = std::find(m_transient.begin(), m_transient.end(), editor) != m_transient.end();
    if (transient == has)
        return;
    if (transient)
        m_transient.push_back(editor);
    else
        m_transient.erase(std::remove(m_transient.begin(), m_transient.end(), editor), m_transient.end());

    fire(IGroupModelChangeEvent{GroupModelChangeKind::EditorTransient, editor, editorIndex, std::nullopt, std::nullopt,
                                std::nullopt});
}

void EditorGroupModel::doPin(const EditorInputPtr &editor, int editorIndex)
{
    if (isPinned(editor))
        return; // 只能 pin 预览页
    setTransient(editor, false);
    m_preview = nullptr;
    fire(IGroupModelChangeEvent{GroupModelChangeKind::EditorPin, editor, editorIndex, std::nullopt, std::nullopt,
                                std::nullopt});
}

void EditorGroupModel::doUnpin(const EditorInputPtr &editor, int editorIndex)
{
    if (!isPinned(editor))
        return; // 只能 unpin 固定页
    const EditorInputPtr oldPreview = m_preview;
    m_preview = editor;
    fire(IGroupModelChangeEvent{GroupModelChangeKind::EditorPin, editor, editorIndex, std::nullopt, std::nullopt,
                                std::nullopt});
    if (oldPreview)
        closeEditor(oldPreview, EditorCloseContext::Unpin);
}

void EditorGroupModel::doStick(const EditorInputPtr &editor, int editorIndex)
{
    Q_UNUSED(editorIndex);
    if (isSticky(editor))
        return;
    pin(editor);
    const int newEditorIndex = m_sticky + 1;
    moveEditor(editor, newEditorIndex);
    ++m_sticky;
    fire(IGroupModelChangeEvent{GroupModelChangeKind::EditorSticky, editor, newEditorIndex, std::nullopt, std::nullopt,
                                std::nullopt});
}

void EditorGroupModel::doUnstick(const EditorInputPtr &editor, int editorIndex)
{
    Q_UNUSED(editorIndex);
    if (!isSticky(editor))
        return;
    const int newEditorIndex = m_sticky;
    moveEditor(editor, newEditorIndex);
    --m_sticky;
    fire(IGroupModelChangeEvent{GroupModelChangeKind::EditorSticky, editor, newEditorIndex, std::nullopt, std::nullopt,
                                std::nullopt});
}

void EditorGroupModel::doSetSelection(const EditorInputPtr &activeSelected, std::optional<int> activeSelectedIndex,
                                      const std::vector<EditorInputPtr> &inactiveSelected)
{
    const EditorInputPtr previousActive = activeEditor();
    const std::vector<EditorInputPtr> previousSelection = m_selection;

    std::vector<EditorInputPtr> newSelection;
    if (activeSelected)
    {
        newSelection.push_back(activeSelected);
        for (const auto &editor : inactiveSelected)
            if (editor && editor != activeSelected &&
                std::find(newSelection.begin(), newSelection.end(), editor) == newSelection.end())
                newSelection.push_back(editor);
    }
    m_selection = newSelection;

    const bool activeChanged = activeSelected && activeSelectedIndex.has_value() && previousActive != activeSelected;
    if (activeChanged)
    {
        // 置前 MRU。
        const int mruIndex = indexIn(m_mru, activeSelected);
        if (mruIndex >= 0)
            removeAt(m_mru, mruIndex);
        m_mru.insert(m_mru.begin(), activeSelected);
        fire(IGroupModelChangeEvent{GroupModelChangeKind::EditorActive, activeSelected, activeSelectedIndex,
                                    std::nullopt, std::nullopt, std::nullopt});
    }

    if (activeChanged || previousSelection.size() != newSelection.size() ||
        std::any_of(previousSelection.begin(), previousSelection.end(), [&newSelection](const EditorInputPtr &e) {
            return std::find(newSelection.begin(), newSelection.end(), e) == newSelection.end();
        }))
    {
        fire(IGroupModelChangeEvent{GroupModelChangeKind::EditorsSelection, std::nullopt, std::nullopt, std::nullopt,
                                    std::nullopt, std::nullopt});
    }
}

bool EditorGroupModel::doIsSelected(const EditorInputPtr &editor) const
{
    return std::find(m_selection.begin(), m_selection.end(), editor) != m_selection.end();
}

void EditorGroupModel::replaceEditor(const EditorInputPtr &toReplace, const EditorInputPtr &replaceWith,
                                     int replaceIndex, bool openNext)
{
    const auto closeResult = doCloseEditor(toReplace, EditorCloseContext::Replace, openNext);
    // 先把新编辑器放进模型再发 close 事件（对位基准注释：避免把正在被重开的输入 dispose 掉）。
    splice(replaceIndex, false, replaceWith);
    if (closeResult)
        fire(IGroupModelChangeEvent{GroupModelChangeKind::EditorClose, closeResult->editor, closeResult->editorIndex,
                                    std::nullopt, closeResult->context, closeResult->sticky});
}

// ---- IEditorGroupModel ----

IEditorOpenResult EditorGroupModel::openEditor(const EditorInputPtr &candidate, const IEditorOpenOptions &options)
{
    const bool makeSticky = options.sticky || (options.index.has_value() && isSticky(*options.index));
    const bool makePinned = options.pinned || options.sticky;
    const bool makeTransient = options.transient;
    const bool makeActive = options.active || !activeEditor() || (!makePinned && m_preview == activeEditor());

    // IEditorOpenOptions.supportSideBySide → IMatchEditorOptions（本仓无 SideBySideEditorInput，签章传递）。
    IMatchEditorOptions matchOptions;
    matchOptions.supportSideBySide = options.supportSideBySide;
    const auto existing = findEditor(candidate, matchOptions);
    if (!existing)
    {
        const EditorInputPtr newEditor = candidate;
        const int indexOfActive = indexOf(activeEditor());

        int targetIndex =
            0; // 对位基准 `let targetIndex: number`：所有分支都会覆盖，显式初始化满足 cppcoreguidelines-init-variables。
        if (options.index.has_value())
            targetIndex = *options.index;
        else if (m_openPositioning == EditorOpenPositioning::First)
        {
            targetIndex = 0;
            if (!makeSticky && targetIndex <= m_sticky && m_sticky >= 0)
                targetIndex = m_sticky + 1;
        }
        else if (m_openPositioning == EditorOpenPositioning::Last)
        {
            targetIndex = int(m_editors.size());
        }
        else
        {
            if (m_openPositioning == EditorOpenPositioning::Left)
                targetIndex = (indexOfActive == 0 || m_editors.empty()) ? 0 : indexOfActive;
            else
                targetIndex = indexOfActive + 1;
            if (!makeSticky && targetIndex <= m_sticky && m_sticky >= 0)
                targetIndex = m_sticky + 1;
        }

        if (makeSticky)
        {
            ++m_sticky;
            if (!(targetIndex <= m_sticky && m_sticky >= 0))
                targetIndex = m_sticky;
        }

        // 插入：pinned 或没有 preview 时追加新页；否则替换 preview。
        if (makePinned || !m_preview)
        {
            splice(targetIndex, false, newEditor);
        }

        if (makeTransient)
            doSetTransient(newEditor, targetIndex, true);

        if (!makePinned)
        {
            if (m_preview)
            {
                int indexOfPreview = indexOf(m_preview);
                if (targetIndex > indexOfPreview)
                    --targetIndex;
                replaceEditor(m_preview, newEditor, targetIndex, !makeActive);
            }
            m_preview = newEditor;
        }

        fire(IGroupModelChangeEvent{GroupModelChangeKind::EditorOpen, newEditor, targetIndex, std::nullopt,
                                    std::nullopt, std::nullopt});

        setSelection(makeActive ? newEditor : activeEditor(), options.inactiveSelection);
        return IEditorOpenResult{newEditor, true};
    }

    // 已存在。
    const EditorInputPtr existingEditor = existing->first;
    const int existingEditorIndex = existing->second;
    doSetTransient(existingEditor, existingEditorIndex,
                   options.transient == false ? false : isTransient(existingEditor));
    if (makePinned)
        doPin(existingEditor, existingEditorIndex);
    setSelection(makeActive ? existingEditor : activeEditor(), options.inactiveSelection);
    if (options.index.has_value())
        moveEditor(existingEditor, *options.index);
    if (makeSticky)
        doStick(existingEditor, indexOf(existingEditor));

    return IEditorOpenResult{existingEditor, false};
}

std::optional<IEditorCloseResult> EditorGroupModel::closeEditor(const EditorInputPtr &candidate,
                                                                EditorCloseContext context, bool openNext)
{
    const auto closeResult = doCloseEditor(candidate, context, openNext);
    if (closeResult)
        fire(IGroupModelChangeEvent{GroupModelChangeKind::EditorClose, closeResult->editor, closeResult->editorIndex,
                                    std::nullopt, closeResult->context, closeResult->sticky});
    return closeResult;
}

std::optional<IEditorCloseResult> EditorGroupModel::doCloseEditor(const EditorInputPtr &candidate,
                                                                  EditorCloseContext context, bool openNext)
{
    const int index = indexOf(candidate);
    if (index < 0)
        return std::nullopt;

    const EditorInputPtr editor = m_editors[size_t(index)];
    const bool sticky = isSticky(index);
    const bool isActiveEditor = activeEditor() == editor;

    if (openNext && isActiveEditor)
    {
        if (int(m_mru.size()) > 1)
        {
            EditorInputPtr newActive;
            if (m_focusRecentEditorAfterClose)
                newActive = m_mru[1]; // active 恒在 mru[0]
            else
                newActive =
                    (index == int(m_editors.size()) - 1) ? findIn(m_editors, index - 1) : findIn(m_editors, index + 1);
            std::vector<EditorInputPtr> newInactive;
            for (const auto &selected : m_selection)
                if (selected != editor && selected != newActive)
                    newInactive.push_back(selected);
            doSetSelection(newActive, indexOf(newActive), newInactive);
        }
        else
        {
            doSetSelection(nullptr, std::nullopt, {});
        }
    }
    else if (!isActiveEditor)
    {
        if (doIsSelected(editor))
        {
            std::vector<EditorInputPtr> newInactive;
            for (const auto &selected : m_selection)
                if (selected != editor && selected != activeEditor())
                    newInactive.push_back(selected);
            doSetSelection(activeEditor(), indexOf(activeEditor()), newInactive);
        }
    }

    if (m_preview == editor)
        m_preview = nullptr;

    m_transient.erase(std::remove(m_transient.begin(), m_transient.end(), editor), m_transient.end());
    splice(index, true);
    return IEditorCloseResult{editor, context, index, sticky};
}

EditorInputPtr EditorGroupModel::moveEditor(const EditorInputPtr &candidate, int toIndex)
{
    if (toIndex >= int(m_editors.size()))
        toIndex = int(m_editors.size()) - 1;
    else if (toIndex < 0)
        toIndex = 0;

    const int index = indexOf(candidate);
    if (index < 0 || toIndex == index)
        return nullptr;

    const EditorInputPtr editor = m_editors[size_t(index)];
    const int previousSticky = m_sticky;

    if (index <= m_sticky && m_sticky >= 0 && toIndex > m_sticky)
        --m_sticky;
    else if (!(index <= m_sticky && m_sticky >= 0) && toIndex <= m_sticky)
        ++m_sticky;

    removeAt(m_editors, index);
    m_editors.insert(m_editors.begin() + toIndex, editor);

    fire(IGroupModelChangeEvent{GroupModelChangeKind::EditorMove, editor, toIndex, index, std::nullopt, std::nullopt});
    if (previousSticky != m_sticky)
        fire(IGroupModelChangeEvent{GroupModelChangeKind::EditorSticky, editor, toIndex, std::nullopt, std::nullopt,
                                    std::nullopt});
    return editor;
}

EditorInputPtr EditorGroupModel::setActive(const EditorInputPtr &candidate)
{
    if (!candidate)
    {
        fireGroupActive();
        return nullptr;
    }
    setEditorActive(candidate);
    return candidate;
}

void EditorGroupModel::setEditorActive(const EditorInputPtr &candidate)
{
    const auto res = findEditor(candidate);
    if (!res)
        return;
    doSetSelection(res->first, res->second, {});
}

void EditorGroupModel::setSelection(const EditorInputPtr &activeSelected,
                                    const std::vector<EditorInputPtr> &inactiveSelected)
{
    const auto res = findEditor(activeSelected);
    if (!res)
        return;

    std::vector<EditorInputPtr> inactive;
    for (const auto &candidate : inactiveSelected)
    {
        const auto found = findEditor(candidate);
        if (!found)
            return;
        if (found->first == res->first)
            continue;
        if (std::find(inactive.begin(), inactive.end(), found->first) == inactive.end())
            inactive.push_back(found->first);
    }
    doSetSelection(res->first, res->second, inactive);
}

void EditorGroupModel::setIndex()
{
    fire(IGroupModelChangeEvent{GroupModelChangeKind::GroupIndex, std::nullopt, std::nullopt, std::nullopt,
                                std::nullopt, std::nullopt});
}

void EditorGroupModel::setLabel()
{
    fire(IGroupModelChangeEvent{GroupModelChangeKind::GroupLabel, std::nullopt, std::nullopt, std::nullopt,
                                std::nullopt, std::nullopt});
}

void EditorGroupModel::fireGroupActive()
{
    fire(IGroupModelChangeEvent{GroupModelChangeKind::GroupActive, std::nullopt, std::nullopt, std::nullopt,
                                std::nullopt, std::nullopt});
}

EditorInputPtr EditorGroupModel::pin(const EditorInputPtr &candidate)
{
    const auto res = findEditor(candidate);
    if (!res)
        return nullptr;
    doPin(res->first, res->second);
    return res->first;
}

EditorInputPtr EditorGroupModel::unpin(const EditorInputPtr &candidate)
{
    const auto res = findEditor(candidate);
    if (!res)
        return nullptr;
    doUnpin(res->first, res->second);
    return res->first;
}

EditorInputPtr EditorGroupModel::stick(const EditorInputPtr &candidate)
{
    const auto res = findEditor(candidate);
    if (!res)
        return nullptr;
    doStick(res->first, res->second);
    return res->first;
}

EditorInputPtr EditorGroupModel::unstick(const EditorInputPtr &candidate)
{
    const auto res = findEditor(candidate);
    if (!res)
        return nullptr;
    doUnstick(res->first, res->second);
    return res->first;
}

EditorInputPtr EditorGroupModel::setTransient(const EditorInputPtr &candidate, bool transient)
{
    if (!transient && m_transient.empty())
        return nullptr;
    const auto res = findEditor(candidate);
    if (!res)
        return nullptr;
    doSetTransient(res->first, res->second, transient);
    return res->first;
}

void EditorGroupModel::lock(bool locked)
{
    if (m_locked != locked)
    {
        m_locked = locked;
        fire(IGroupModelChangeEvent{GroupModelChangeKind::GroupLocked, std::nullopt, std::nullopt, std::nullopt,
                                    std::nullopt, std::nullopt});
    }
}

void EditorGroupModel::notifyEditorDirty(const EditorInputPtr &editor)
{
    const int editorIndex = indexOf(editor);
    if (editorIndex < 0)
        return;
    fire(IGroupModelChangeEvent{GroupModelChangeKind::EditorDirty, editor, editorIndex, std::nullopt, std::nullopt,
                                std::nullopt});
}

void EditorGroupModel::notifyEditorLabel(const EditorInputPtr &editor)
{
    // 对位基准 registerEditorListeners → editor.onDidChangeLabel → EDITOR_LABEL。
    const int editorIndex = indexOf(editor);
    if (editorIndex < 0)
        return;
    fire(IGroupModelChangeEvent{GroupModelChangeKind::EditorLabel, editor, editorIndex, std::nullopt, std::nullopt,
                                std::nullopt});
}

void EditorGroupModel::notifyEditorCapabilities(const EditorInputPtr &editor)
{
    // 对位基准 registerEditorListeners → editor.onDidChangeCapabilities → EDITOR_CAPABILITIES。
    const int editorIndex = indexOf(editor);
    if (editorIndex < 0)
        return;
    fire(IGroupModelChangeEvent{GroupModelChangeKind::EditorCapabilities, editor, editorIndex, std::nullopt,
                                std::nullopt, std::nullopt});
}

void EditorGroupModel::notifyEditorWillDispose(const EditorInputPtr &editor)
{
    // 对位基准 registerEditorListeners → Event.once(editor.onWillDispose) → EDITOR_WILL_DISPOSE。
    const int editorIndex = indexOf(editor);
    if (editorIndex < 0)
        return;
    fire(IGroupModelChangeEvent{GroupModelChangeKind::EditorWillDispose, editor, editorIndex, std::nullopt,
                                std::nullopt, std::nullopt});
}

std::unique_ptr<EditorGroupModel> EditorGroupModel::clone() const
{
    // 对位基准 clone()：createInstance 分配新 id，随后只复制 editors/mru/preview/
    // selection/sticky（不复制 locked/配置）。这里额外带上序列化器与配置，确保 clone
    // 可独立序列化（C++ 无 DI 容器注入，需显式传递），id 仍按基准分配新值。
    auto result = std::make_unique<EditorGroupModel>();
    result->m_editors = m_editors;
    result->m_mru = m_mru;
    result->m_preview = m_preview;
    result->m_selection = m_selection;
    result->m_sticky = m_sticky;
    result->m_openPositioning = m_openPositioning;
    result->m_focusRecentEditorAfterClose = m_focusRecentEditorAfterClose;
    result->m_serialize = m_serialize;
    result->m_deserialize = m_deserialize;
    return result;
}

ISerializedEditorGroupModel EditorGroupModel::serialize() const
{
    std::vector<EditorInputPtr> serializableEditors;
    std::vector<ISerializedEditorInput> serializedEditors;
    std::optional<int> serializablePreviewIndex;
    int serializableSticky = m_sticky;

    for (int i = 0; i < int(m_editors.size()); ++i)
    {
        const EditorInputPtr editor = m_editors[size_t(i)];
        bool canSerialize = false;
        if (m_serialize)
        {
            const auto value = m_serialize(editor);
            if (value.has_value())
            {
                canSerialize = true;
                serializedEditors.push_back(ISerializedEditorInput{editor->resource().mime, *value});
                serializableEditors.push_back(editor);
                if (m_preview == editor)
                    serializablePreviewIndex = int(serializableEditors.size()) - 1;
            }
        }
        if (!canSerialize && m_sticky >= 0 && i <= m_sticky)
            --serializableSticky;
    }

    std::vector<int> serializableMru;
    for (const auto &editor : m_mru)
    {
        const int index = indexOf(editor, &serializableEditors);
        if (index >= 0)
            serializableMru.push_back(index);
    }

    ISerializedEditorGroupModel out;
    out.id = m_id;
    out.locked = m_locked;
    out.editors = serializedEditors;
    out.mru = serializableMru;
    out.preview = serializablePreviewIndex;
    if (serializableSticky >= 0)
        out.sticky = serializableSticky;
    return out;
}

GroupIdentifier EditorGroupModel::deserialize(const ISerializedEditorGroupModel &data)
{
    GroupIdentifier id = data.id;
    g_nextId = std::max(g_nextId, id + 1);

    m_locked = data.locked;

    // 对位基准 deserialize：data.sticky 在反序列化失败的 sticky 编辑器处前移。
    // 基准是 TS 可变对象直接 `data.sticky--`；C++ 的 data 是 const 引用，用局部副本承载
    // 同样的递减语义，避免对 const 入参 const_cast（未定义行为），最后统一写回 m_sticky。
    std::optional<int> sticky = data.sticky;
    for (int index = 0; index < int(data.editors.size()); ++index)
    {
        const ISerializedEditorInput &entry = data.editors[size_t(index)];
        EditorInputPtr editor;
        if (m_deserialize)
            editor = m_deserialize(entry.id, entry.value);
        if (!editor && sticky.has_value() && index <= *sticky)
            --(*sticky);
        if (editor)
            m_editors.push_back(editor);
    }

    for (const int index : data.mru)
        if (const EditorInputPtr editor = findIn(m_editors, index))
            m_mru.push_back(editor);

    if (!m_mru.empty())
        m_selection.push_back(m_mru.front());

    if (data.preview.has_value())
        m_preview = findIn(m_editors, *data.preview);

    if (sticky.has_value())
        m_sticky = *sticky;

    return id;
}

} // namespace nextpilot::plotscope::workbench
