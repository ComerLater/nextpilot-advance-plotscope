#include "ScintillaEditorProvider.h"

#include "ScintillaEditorWidget.h"
#include "ScintillaLexerFactory.h"
#include "base/common/uri.h"
#include "editor/common/languageService.h"
#include "platform/files/common/files.h"
#include "workbench/common/editor/editorInput.h"

#include "Scintilla.h"

#include <QFile>
#include <QFileInfo>
#include <QSaveFile>

namespace nextpilot::plotscope::scintillaeditor {

namespace {
// 对位基准 TextFileEditor 的大文件上限（本仓既有取值 5 MiB，不随退役改变）：
// 超过则正文不装载、编辑器只给提示（载入判定与提示同源，避免两处阈值漂移）。
constexpr qint64 kMaxTextFileBytes = 5LL * 1024 * 1024;
QString refKeyOf(const workbench::IResourceEditorInput &ref) { return ref.resource + QLatin1Char('\n') + ref.mime; }
} // namespace

// 对位基准 TextFileWorkingCopy：一个文件一份模型（文本 + 脏态 + 保存），
// 多组视图共享它。保存/脏态归 EditorInput（对位 VSCode editorInput.ts:249/63/72），
// provider 只建输入与视图。Qt 以 QByteArray 承载文本（Scintilla 按字节，含内嵌 \0）。
class ScintillaEditorProvider::ScintillaEditorInput final : public workbench::EditorInput
{
public:
    // saveAs 产出的输入由 setText 填充、不读盘，fileService 可为空。
    explicit ScintillaEditorInput(const workbench::IResourceEditorInput &ref,
                                  files::IFileService *fileService = nullptr)
        : m_ref(ref), m_fileService(fileService)
    {
    }

    workbench::IResourceEditorInput resource() const override { return m_ref; }
    bool isDirty() const override { return m_dirty; }
    void setDirtyCallback(std::function<void(bool)> callback) override { m_dirtyCallback = std::move(callback); }
    // 对位基准 EditorInput.capabilities / isReadonly：加载失败（unavailable）时为只读。
    workbench::EditorInputCapabilities capabilities() const override
    {
        return m_unavailable ? workbench::EditorInputCapabilities::Readonly : workbench::EditorInputCapabilities::None;
    }
    bool save() override
    {
        if (m_ref.resource.isEmpty() || m_unavailable)
            return false;
        QSaveFile file(m_ref.resource);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
            return false;
        if (file.write(m_text) != m_text.size())
            return false;
        if (!file.commit())
            return false;
        setDirty(false);
        notifySaved();
        return true;
    }
    void addSaveListener(std::function<void()> listener) override { m_saveListeners.append(std::move(listener)); }
    void notifySaved()
    {
        for (const auto &listener : m_saveListeners)
            if (listener)
                listener();
    }
    // 对位基准 AbstractTextResourceEditorInput.doSave(saveAs=true)：落盘到新资源后返回
    // "新资源身份的 input"（基准返回 {resource: target}，由 editorService 替换）。
    // 新输入复用同一份模型文本、共享保存通知链；调用方（EditorService）据此替换旧 input。
    workbench::EditorInputPtr saveAs(const workbench::IResourceEditorInput &ref) override
    {
        if (ref.resource.isEmpty())
            return nullptr;
        QSaveFile file(ref.resource);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
            return nullptr;
        if (file.write(m_text) != m_text.size())
            return nullptr;
        if (!file.commit())
            return nullptr;
        auto result = std::make_shared<ScintillaEditorInput>(ref);
        result->m_text = m_text;
        setDirty(false);
        notifySaved();
        return result;
    }

    const QByteArray &text() const { return m_text; }
    bool available() const { return !m_unavailable; }

    void setText(const QByteArray &text) { m_text = text; }
    void setDirty(bool dirty)
    {
        if (m_dirty == dirty)
            return;
        m_dirty = dirty;
        if (m_dirtyCallback)
            m_dirtyCallback(dirty);
    }
    bool load()
    {
        // 对位 VSCode TextFileWorkingCopy：经 platform IFileService 读盘；bare QFile 兜底。
        const foundation::URI uri = foundation::URI::file(m_ref.resource);
        if (m_fileService)
        {
            files::IStat stat;
            if (!m_fileService->resolve(uri, stat) || stat.type != files::FileType::File ||
                stat.size > kMaxTextFileBytes)
            {
                m_unavailable = true;
                return false;
            }
            QByteArray bytes;
            if (!m_fileService->readFile(uri, bytes))
            {
                m_unavailable = true;
                return false;
            }
            m_text = std::move(bytes);
            m_dirty = false;
            return true;
        }
        const QFileInfo info(m_ref.resource);
        if (!info.isFile() || info.size() > kMaxTextFileBytes)
        {
            m_unavailable = true;
            return false;
        }
        QFile file(m_ref.resource);
        if (!file.open(QIODevice::ReadOnly))
        {
            m_unavailable = true;
            return false;
        }
        m_text = file.readAll();
        m_dirty = false;
        return true;
    }

private:
    workbench::IResourceEditorInput m_ref;
    files::IFileService *m_fileService = nullptr;
    QByteArray m_text;
    bool m_dirty = false;
    bool m_unavailable = false;
    std::function<void(bool)> m_dirtyCallback;
    QList<std::function<void()>> m_saveListeners;
};

ScintillaEditorProvider::ScintillaEditorProvider(workbench::IThemeService *theme,
                                                 workbench::IStatusbarService *statusbar,
                                                 workbench::IDebugService *debug, files::IFileService *fileService,
                                                 workbench::ILanguageService *languages,
                                                 workbench::IConfigurationService *configuration)
    : m_theme(theme), m_statusbar(statusbar), m_debug(debug), m_fileService(fileService), m_languages(languages),
      m_configuration(configuration)
{
    // 跨视图同步防抖（对位基准 TextFileWorkingCopy）：连续输入只对齐一次，避免逐键 O(N) 拷贝。
    m_syncTimer.setSingleShot(true);
    m_syncTimer.setInterval(150);
    QObject::connect(&m_syncTimer, &QTimer::timeout, [this]() { flushSync(); });
}

bool ScintillaEditorProvider::canOpen(const workbench::IResourceEditorInput &ref) const
{
    // 对位基准 file 编辑器选型：只看 scheme=file，不检查资源是否已存在（新建/尚未落盘也要能打开）。
    // 语言只决定 lexer（高亮/折叠），不决定能不能打开——未注册语言按纯文本显示。
    Q_UNUSED(ref);
    return true;
}

ScintillaEditorProvider::ScintillaEditorInput *
ScintillaEditorProvider::inputFor(const workbench::IResourceEditorInput &ref)
{
    return static_cast<ScintillaEditorInput *>(m_inputs.value(refKeyOf(ref)).get());
}

std::shared_ptr<workbench::EditorInput> ScintillaEditorProvider::createInput(const workbench::IResourceEditorInput &ref)
{
    const QString key = refKeyOf(ref);
    const auto existing = m_inputs.constFind(key);
    if (existing != m_inputs.constEnd() && existing.value())
        return existing.value();
    auto input = std::make_shared<ScintillaEditorInput>(ref, m_fileService);
    input->load();
    input->setDirtyCallback([this](bool) { emitDirty(); });
    m_inputs.insert(key, input);
    return input;
}

QWidget *ScintillaEditorProvider::createView(const std::shared_ptr<workbench::EditorInput> &in,
                                             const workbench::IResourceEditorInput &ref, QWidget *parent)
{
    const QString key = refKeyOf(ref);
    if (!in || in->resource().resource != ref.resource || in->resource().mime != ref.mime)
        return nullptr;
    ScintillaEditorInput *input = dynamic_cast<ScintillaEditorInput *>(in.get());
    if (input == nullptr)
        return nullptr;

    auto *editor = new ScintillaEditorWidget(m_theme, ref, parent, m_statusbar, m_languages, m_configuration);
    // 对位 VSCode BreakpointEditorContribution 注入 IDebugService：断点 decoration 由 DebugModel 驱动。
    editor->setDebugService(m_debug);
    // 对位 VSCode TextFileEditor：外部变更监听经 IFileService.watch/onDidFilesChange（老自管 watcher 退役）。
    editor->setFileService(m_fileService);
    if (input->available())
        editor->applyModelText(input->text());
    else
    {
        // 对位基准 TextFileEditor 的不可用表现（本仓既有阈值 5 MiB）：正文不装载时只读，
        // 并在文档里写明原因——用户看到"为什么没内容"，不是一份空白可编辑文档。
        const QFileInfo info(ref.resource);
        const QString notice = info.isFile() && info.size() > kMaxTextFileBytes
                                   ? QStringLiteral("文件过大，未打开（上限 5 MiB）：%1").arg(ref.resource)
                                   : QStringLiteral("无法读取文件：%1").arg(ref.resource);
        const QByteArray bytes = notice.toUtf8();
        editor->send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>(bytes.constData()));
        editor->send(SCI_SETREADONLY, 1);
        editor->send(SCI_EMPTYUNDOBUFFER);
    }
    wireDirtyCallback(editor);
    // save listener 存在 EditorInput 内，生命周期长于 widget（页签关闭即销毁 widget）。
    // 裸捕获会在关闭页签后 saveAll/save 时回调悬垂指针 → QPointer 守卫使其自动失效。
    // （dirtyCallback 存在 widget 自身内、随 widget 一起销毁，无此问题，无需守卫。）
    QPointer<ScintillaEditorWidget> guarded(editor);
    input->addSaveListener([guarded]() {
        if (guarded)
            guarded->markSaved();
    });
    m_widgets[key].append(editor);
    return editor;
}

QWidget *ScintillaEditorProvider::createEditor(const workbench::IResourceEditorInput &ref, QWidget *parent)
{
    auto input = createInput(ref);
    return createView(input, ref, parent);
}

void ScintillaEditorProvider::wireDirtyCallback(ScintillaEditorWidget *editor)
{
    editor->setDirtyCallback([this, editor](bool dirty) {
        if (m_syncing)
            return;
        ScintillaEditorInput *input = inputFor(editor->resource());
        if (input == nullptr)
            return;
        input->setText(editor->content()); // 模型随每次编辑即时更新
        input->setDirty(dirty);
        syncViews(editor);
        emitDirty();
    });
}

void ScintillaEditorProvider::syncViews(ScintillaEditorWidget *source)
{
    if (m_syncing || source == nullptr)
        return;
    if (inputFor(source->resource()) == nullptr)
        return;
    // 换资源编辑时先把上一份待同步的视图对齐，单槽位不漏前一个资源（对位基准 TextFileWorkingCopy）。
    if (!m_pendingKey.isEmpty() && m_pendingKey != refKeyOf(source->resource()))
        flushSync();
    m_pendingKey = refKeyOf(source->resource());
    m_pendingSource = source;
    m_syncTimer.start();
}

void ScintillaEditorProvider::flushSync()
{
    const QString key = m_pendingKey;
    ScintillaEditorWidget *source = m_pendingSource.data();
    m_syncTimer.stop();
    m_pendingKey.clear();
    m_pendingSource.clear();
    ScintillaEditorInput *input =
        m_inputs.value(key) ? static_cast<ScintillaEditorInput *>(m_inputs.value(key).get()) : nullptr;
    if (input == nullptr)
        return;

    m_syncing = true;
    struct SyncGuard
    {
        explicit SyncGuard(bool &flag) : flag(flag) {}
        ~SyncGuard() { flag = false; }
        bool &flag;
    } guard(m_syncing);

    for (const QPointer<ScintillaEditorWidget> &widget : m_widgets.value(key))
    {
        if (widget.isNull() || widget.data() == source)
            continue;
        // 选区两处保留；undo 栈由 REPLACETARGET 局部替换保住（对位基准局部替换）。
        const auto sel = widget->selection();
        widget->replaceContentPreservingUndo(input->text());
        widget->setSelection(sel);
    }
}

void ScintillaEditorProvider::emitDirty()
{
    if (m_dirtyCallback)
        m_dirtyCallback(isDirty());
}

bool ScintillaEditorProvider::save(const workbench::IResourceEditorInput &ref)
{
    // 兼容保留：工作台主路径已改走 EditorService.save(input) → EditorInput.save；
    // 这里转给输入（单一保存语义），视图清脏由 input 的 save listener 统一通知。
    ScintillaEditorInput *input = inputFor(ref);
    return input != nullptr && input->save();
}

bool ScintillaEditorProvider::saveAs(const workbench::IResourceEditorInput &ref)
{
    // 兼容口（CustomTextEditorProvider::saveAs 为 bool，见 editorInput.h）：
    // 转调输入的新契约（返回新资源身份的输入），成功则按新资源重键本 provider 的模型/视图表。
    // 工作台主路径走 EditorService.saveAs → EditorInput.saveAs，不经此口。
    for (auto it = m_inputs.begin(); it != m_inputs.end(); ++it)
    {
        auto *input = static_cast<ScintillaEditorInput *>(it.value().get());
        if (!input)
            continue;
        // 用 saveAs 返回的新资源身份 input 替换模型表旧条目：旧 input 的 resource() 仍是
        // 旧路径，按新键重插旧对象会让键与身份错位、脏态回写错文件。新 input 共享同一份文本。
        auto savedAs = input->saveAs(ref);
        if (!savedAs)
            continue;
        const QString oldKey = it.key();
        auto widgets = m_widgets.take(oldKey);
        m_inputs.remove(oldKey);
        if (refKeyOf(ref) != oldKey)
        {
            m_inputs.insert(refKeyOf(ref), savedAs);
            m_widgets.insert(refKeyOf(ref), widgets);
        }
        else
        {
            m_inputs.insert(oldKey, savedAs);
            m_widgets.insert(oldKey, widgets);
        }
        return true;
    }
    return false;
}

bool ScintillaEditorProvider::isDirty() const
{
    for (const auto &input : m_inputs)
        if (input && input->isDirty())
            return true;
    return false;
}

void ScintillaEditorProvider::setDirtyCallback(std::function<void(bool)> callback)
{
    m_dirtyCallback = std::move(callback);
}

} // namespace nextpilot::plotscope::scintillaeditor
