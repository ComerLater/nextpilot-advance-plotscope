#include "workbench/contrib/files/browser/editors/textFileEditorTracker.h"
#include "workbench/contrib/files/browser/editors/textFileEditor.h"
#include "workbench/services/workingCopy/common/workingCopyService.h"

#include "base/common/uri.h"
#include "platform/files/common/files.h"

#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QMimeDatabase>
#include <QMimeType>
#include <QSaveFile>
#include <QSignalBlocker>
#include <QTextCursor>

namespace nextpilot::plotscope::workbench::files {

// 本命名空间也叫 files，直接用 files:: 会自指；显式别名指向 platform/files 契约。
namespace psfiles = nextpilot::plotscope::files;

namespace {
// 文本页只接有界文件；超出上限不读入内存，避免打开大文件时卡住 UI 线程。
constexpr qint64 kMaxTextFileBytes = 5LL * 1024 * 1024;

QString refKeyOf(const IResourceEditorInput &ref) { return ref.resource + QLatin1Char('\n') + ref.mime; }
} // namespace

// 对位 vscode 的 text file input：一个文件一份模型（文本 + 脏态 + 保存），
// 多组视图共享它；每个视图仍持有自己的页面文档，内容由 provider 对齐。
class TextEditorProvider::TextFileInput final : public nextpilot::plotscope::workbench::EditorInput,
                                                public nextpilot::plotscope::workbench::IWorkingCopy
{
public:
    // saveAs 产出的输入由 setText 填充、不读盘，fileService 可为空。
    explicit TextFileInput(const IResourceEditorInput &ref, psfiles::IFileService *fileService = nullptr)
        : m_ref(ref), m_fileService(fileService)
    {
    }
    ~TextFileInput() override
    {
        // base::IDisposable 的 unique_ptr 析构只 delete、不调 dispose()（LambdaDisposable
        // 的 lambda 仅在显式 dispose 时执行），故此处必须显式撤销 WorkingCopyService 登记，
        // 否则 registry 残留悬空指针。须在被销毁对象仍完整时（析构函数体内）执行。
        if (m_registration)
            m_registration->dispose();
    }

    IResourceEditorInput resource() const override { return m_ref; }
    bool isDirty() const override { return m_dirty; }
    void setDirtyCallback(std::function<void(bool)> callback) override { m_dirtyCallback = std::move(callback); }

    // ---- IWorkingCopy（对位基准 StoredFileWorkingCopy/TextFileEditorModel 作为 working copy）----
    workbench::IWorkingCopyIdentifier identifier() const override
    {
        return {QStringLiteral("workbench.editor.text"), m_ref.resource};
    }
    QString name() const override { return m_ref.label.isEmpty() ? m_ref.resource : m_ref.label; }
    QByteArray backupContent() const override { return m_text.toUtf8(); }
    // 崩溃恢复回填：写入共享模型并标脏，随后经 provider 同步到所有视图（对位基准
    // textFileEditorModel.resolve 读回备份后 value 进入模型并标脏）。
    bool applyBackupContent(const QByteArray &content) override
    {
        if (m_unavailable.isEmpty() && m_text == QString::fromUtf8(content))
            return false;
        m_text = QString::fromUtf8(content);
        m_unavailable.clear();
        setDirty(true);
        emitContentChanged();
        return true;
    }
    void setContentChangedCallback(std::function<void()> cb) { m_contentChangedCallback = std::move(cb); }
    void emitContentChanged()
    {
        if (m_contentChangedCallback)
            m_contentChangedCallback();
        // 对位基准 workingCopy.onDidChangeContent → tracker.scheduleBackup。
        workbench::WorkingCopyService::instance().notifyChanged(this);
    }
    // WorkingCopyService 注册句柄：随输入析构自动撤销登记，避免悬空指针。
    void setRegistration(std::unique_ptr<base::IDisposable> reg) { m_registration = std::move(reg); }
    // 对位基准 EditorInput.capabilities / isReadonly：加载失败时只读。
    EditorInputCapabilities capabilities() const override
    {
        return isAvailable() ? EditorInputCapabilities::None : EditorInputCapabilities::Readonly;
    }

    const QString &text() const { return m_text; }
    const QString &unavailable() const { return m_unavailable; }
    bool isAvailable() const { return m_unavailable.isEmpty(); }

    void setText(const QString &text) { m_text = text; }
    // 不可显示（非文本格式/读盘失败）：输入转只读并保留原因，视图据此渲染提示页。
    void markUnavailable(const QString &message)
    {
        m_unavailable = message;
        m_dirty = false;
    }
    void setDirty(bool dirty)
    {
        if (m_dirty == dirty)
            return;
        m_dirty = dirty;
        if (m_dirtyCallback)
            m_dirtyCallback(dirty);
        // 对位基准 workingCopy.onDidChangeDirty → tracker.onDidChangeDirty：
        // 脏→scheduleBackup，干净→discardBackup（保存后清备份）。
        workbench::WorkingCopyService::instance().notifyChanged(this);
    }

    bool load()
    {
        // 对位 VSCode TextFileWorkingCopy：经 platform IFileService 读盘（resolve 门禁 +
        // readFile 取字节），bare QFile 仅作无服务注入时的兜底（minimal 独立测试构造）。
        const foundation::URI uri = foundation::URI::file(m_ref.resource);
        if (m_fileService)
        {
            psfiles::IStat stat;
            if (!m_fileService->resolve(uri, stat) || stat.type != psfiles::FileType::File)
                return fail(QStringLiteral("文件不存在：%1").arg(m_ref.resource));
            if (stat.size > kMaxTextFileBytes)
                return fail(QStringLiteral("文件过大，未打开（上限 5 MiB）：%1").arg(m_ref.resource));
            QByteArray bytes;
            if (!m_fileService->readFile(uri, bytes))
                return fail(QStringLiteral("无法读取文件：%1").arg(m_ref.resource));
            m_text = QString::fromUtf8(bytes);
            m_dirty = false;
            return true;
        }
        const QFileInfo info(m_ref.resource);
        if (!info.isFile())
            return fail(QStringLiteral("文件不存在：%1").arg(m_ref.resource));
        if (info.size() > kMaxTextFileBytes)
            return fail(QStringLiteral("文件过大，未打开（上限 5 MiB）：%1").arg(m_ref.resource));
        QFile file(m_ref.resource);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
            return fail(QStringLiteral("无法读取文件：%1").arg(m_ref.resource));
        m_text = QString::fromUtf8(file.readAll());
        m_dirty = false;
        return true;
    }

    bool save() override
    {
        if (m_ref.resource.isEmpty() || !isAvailable())
            return false;
        QSaveFile file(m_ref.resource);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
            return false;
        file.write(m_text.toUtf8());
        if (!file.commit())
            return false;
        setDirty(false);
        notifySaved();
        return true;
    }
    void addSaveListener(std::function<void()> listener) override { m_saveListeners.append(std::move(listener)); }

    // 对位基准 AbstractTextResourceEditorInput.doSave(saveAs=true)：另存到新资源后返回
    // 新资源身份的输入（基准返回 {resource: target}），由 EditorService 据此替换旧 input。
    EditorInputPtr saveAs(const IResourceEditorInput &ref) override
    {
        if (ref.resource.isEmpty() || !isAvailable())
            return nullptr;
        QSaveFile file(ref.resource);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
            return nullptr;
        file.write(m_text.toUtf8());
        if (!file.commit())
            return nullptr;
        auto result = std::make_shared<TextFileInput>(ref);
        result->m_text = m_text;
        setDirty(false);
        notifySaved();
        return result;
    }

    void notifySaved()
    {
        for (const auto &listener : m_saveListeners)
            if (listener)
                listener();
        // 对位基准 workingCopy.onDidSave → service.onDidSave（workingCopyService.ts:203）：
        // 显式保存成功后转发给服务，供 history/accessibility 等消费者订阅。
        workbench::IWorkingCopySaveEvent saveEvent;
        saveEvent.reason = workbench::SaveReason::Explicit;
        workbench::WorkingCopyService::instance().notifySaved(this, saveEvent);
    }

private:
    bool fail(const QString &message)
    {
        m_unavailable = message;
        m_dirty = false;
        return false;
    }

    IResourceEditorInput m_ref;
    psfiles::IFileService *m_fileService = nullptr;
    QString m_text;
    QString m_unavailable;
    bool m_dirty = false;
    std::function<void(bool)> m_dirtyCallback;
    std::function<void()> m_contentChangedCallback;
    QList<std::function<void()>> m_saveListeners;
    std::unique_ptr<base::IDisposable> m_registration;
};

bool TextEditorProvider::canOpen(const IResourceEditorInput &ref) const
{
    if (ref.resource.isEmpty())
        return false;
    const QFileInfo info(ref.resource);
    if (!info.exists() || !info.isFile())
        return false;
    if (isTextMime(ref.mime))
        return true;
    // 选型热路径只按扩展名判定，不做内容嗅探；无扩展名的文本由打开方给出的 mime 命中。
    const QMimeType byFile = QMimeDatabase().mimeTypeForFile(info, QMimeDatabase::MatchExtension);
    return byFile.isValid() && byFile.inherits(QStringLiteral("text/plain"));
}

TextEditorProvider::TextEditorProvider(IThemeService *theme, psfiles::IFileService *fileService,
                                       std::function<void(const QPoint &)> contextMenuHandler)
    : m_theme(theme), m_fileService(fileService), m_contextMenuHandler(std::move(contextMenuHandler))
{
    m_syncTimer.setSingleShot(true);
    m_syncTimer.setInterval(150);
    QObject::connect(&m_syncTimer, &QTimer::timeout, [this]() { flushSync(); });
}

TextEditorProvider::~TextEditorProvider()
{
    m_syncTimer.stop();
    for (const auto &widgets : m_widgets)
        for (const auto &widget : widgets)
            if (!widget.isNull())
            {
                widget->setDirtyCallback({});
                widget->setSavedCallback({});
            }
    // 输入可能与 EditorService 共同持有；provider 先销毁时解绑回调，避免回调打到已释放的 this。
    for (const auto &input : m_inputs)
        if (input)
            input->setDirtyCallback({});
}

TextEditorProvider::TextFileInput *TextEditorProvider::inputFor(const IResourceEditorInput &ref)
{
    return static_cast<TextFileInput *>(m_inputs.value(refKeyOf(ref)).get());
}

workbench::IWorkingCopy *TextEditorProvider::workingCopyFor(const IResourceEditorInput &ref)
{
    // 对位基准 handler.isOpen：按 resource 判断备份是否已有编辑器打开。
    // IWorkingCopyIdentifier = (resource, typeId) 不含 mime，故 working-copy 身份不应依赖 mime。
    // 崩溃恢复经 restoreBackups 构造的 ref 只有 resource（mime 空），若走 inputFor 的
    // resource+'\n'+mime 精确键会命不中已打开编辑器、重复 openEditor 出第二份输入。
    if (IWorkingCopy *exact = inputFor(ref))
        return exact;
    if (ref.resource.isEmpty())
        return nullptr;
    for (auto it = m_inputs.constBegin(); it != m_inputs.constEnd(); ++it)
        if (it.value() && it.value()->resource().resource == ref.resource)
            return static_cast<TextFileInput *>(it.value().get());
    return nullptr;
}

std::shared_ptr<nextpilot::plotscope::workbench::EditorInput>
TextEditorProvider::createInput(const IResourceEditorInput &ref)
{
    const QString key = refKeyOf(ref);
    pruneWidgets(key, true);
    const auto existing = m_inputs.constFind(key);
    if (existing != m_inputs.constEnd() && existing.value())
        return existing.value();

    auto input = std::make_shared<TextFileInput>(ref, m_fileService);
    // 非文本资源不再靠 canOpen 把它让给别人（选型只认 selector/priority），
    // 而是按基准做法在编辑器里给出可见提示：二进制文件不在文本编辑器显示。
    if (!ref.mime.isEmpty() && !isTextMime(ref.mime))
        input->markUnavailable(QStringLiteral("该文件不是文本格式，文本编辑器不显示：%1").arg(ref.resource));
    // load 失败时输入进入 unavailable 状态，createView 据此展示只读提示页，故此处只记日志。
    else if (!input->load())
        qWarning() << "TextFileInput load failed:" << input->unavailable();
    input->setDirtyCallback([this](bool) { emitDirty(); });
    // 对位基准 FileWorkingCopyManager.registerWorkingCopy：输入创建即登记为 working copy，
    // 供 backup tracker 订阅脏态/内容变化落备份；句柄随输入析构自动撤销。
    input->setRegistration(workbench::WorkingCopyService::instance().registerWorkingCopy(input.get()));
    m_inputs.insert(key, input);
    return input;
}

QWidget *TextEditorProvider::createView(const std::shared_ptr<nextpilot::plotscope::workbench::EditorInput> &in,
                                        const IResourceEditorInput &ref, QWidget *parent)
{
    const QString key = refKeyOf(ref);
    pruneWidgets(key, false);
    // 输入必须属于本 provider；不是本 provider 的输入说明调用方串了线，拒绝建视图。
    if (!in || in->resource().resource != ref.resource || in->resource().mime != ref.mime)
        return nullptr;
    // 输入类型必须是本 provider 的输入类：服务层键已按 viewType 隔离，这里再兜一层类型校验。
    TextFileInput *input = dynamic_cast<TextFileInput *>(in.get());
    if (input == nullptr)
        return nullptr;

    auto *editor = new TextFileEditor(ref, parent, m_theme);
    editor->setContextMenuHandler(m_contextMenuHandler);
    if (input->isAvailable())
        editor->applyModelText(input->text());
    else
        editor->applyUnavailable(input->unavailable());
    wireDirtyCallback(editor);
    // 保存后同步保存点：input.save()（中央命令）与视图自保存都经 notifySaved 通知本视图。
    input->addSaveListener([editor]() { editor->markSaved(); });
    // 视图自保存时：模型取最新文本并清脏，再经 notifySaved 通知其它视图清脏。
    editor->setSavedCallback([this, editor]() {
        TextFileInput *input = inputFor(editor->resource());
        if (input == nullptr)
            return;
        input->setText(editor->toPlainText());
        input->setDirty(false);
        // 刚编辑就保存时防抖可能还没到点，先补一次对齐，其它视图才会拿到落盘内容。
        if (m_pendingKey == refKeyOf(editor->resource()))
            flushSync();
        input->notifySaved();
        // 脏态广播由 input->setDirty 一处发出，这里不再重复 emit。
    });
    editor->setModelDirty(input->isDirty());
    m_widgets[key].append(editor);
    return editor;
}

QWidget *TextEditorProvider::createEditor(const IResourceEditorInput &ref, QWidget *parent)
{
    auto input = createInput(ref);
    return createView(input, ref, parent);
}

void TextEditorProvider::pruneWidgets(const QString &key, bool releaseInput)
{
    auto it = m_widgets.find(key);
    if (it == m_widgets.end())
        return;
    QList<QPointer<TextFileEditor>> &widgets = it.value();
    for (int i = widgets.size() - 1; i >= 0; --i)
        if (widgets.at(i).isNull())
            widgets.removeAt(i);
    if (!widgets.isEmpty())
        return;
    m_widgets.erase(it);
    // 视图全关：共享输入一并释放，避免下次打开沿用旧内容与旧脏态。
    if (releaseInput)
        m_inputs.remove(key);
}

bool TextEditorProvider::save(const IResourceEditorInput &ref)
{
    TextFileInput *input = inputFor(ref);
    if (input == nullptr)
        return false;
    // 保存语义与视图清脏都归 input（save listener），provider 只转发。
    return input->save();
}

bool TextEditorProvider::isDirty() const
{
    for (const auto &input : m_inputs)
        if (input && input->isDirty())
            return true;
    return false;
}

void TextEditorProvider::setDirtyCallback(std::function<void(bool)> callback)
{
    m_dirtyCallback = std::move(callback);
    for (const auto &input : m_inputs)
        if (input)
            input->setDirtyCallback([this](bool) { emitDirty(); });
    for (const auto &widgets : m_widgets)
        for (const auto &widget : widgets)
            if (!widget.isNull())
                wireDirtyCallback(widget);
}

void TextEditorProvider::emitDirty()
{
    if (m_dirtyCallback)
        m_dirtyCallback(isDirty());
}

void TextEditorProvider::wireDirtyCallback(TextFileEditor *editor)
{
    // 页签回调取全部共享模型的聚合脏态；单个视图保存后别的资源仍脏时不能报 clean。
    editor->setDirtyCallback([this, editor](bool dirty) {
        if (m_syncing)
            return;
        TextFileInput *input = inputFor(editor->resource());
        if (input == nullptr)
            return;
        input->setText(editor->toPlainText());
        input->setDirty(dirty);
        syncViews(editor);
        emitDirty();
    });
}

void TextEditorProvider::syncViews(TextFileEditor *source)
{
    if (m_syncing || source == nullptr)
        return;
    if (inputFor(source->resource()) == nullptr)
        return;
    // 模型已即时更新；视图间对齐按 150ms 防抖，连续输入只同步一次。
    // 换资源编辑时先把上一份待同步的视图对齐，单槽位不会把前一个资源漏掉。
    if (!m_pendingKey.isEmpty() && m_pendingKey != refKeyOf(source->resource()))
        flushSync();
    m_pendingKey = refKeyOf(source->resource());
    m_pendingSource = source;
    m_syncTimer.start();
}

void TextEditorProvider::flushSync()
{
    const QString key = m_pendingKey;
    m_syncTimer.stop();
    TextFileInput *input = m_inputs.value(key) ? static_cast<TextFileInput *>(m_inputs.value(key).get()) : nullptr;
    if (input == nullptr)
    {
        m_pendingKey.clear();
        m_pendingSource.clear();
        return;
    }

    struct SyncGuard
    {
        explicit SyncGuard(bool &flag) : flag(flag) { flag = true; }
        ~SyncGuard() { flag = false; }
        bool &flag;
    } guard(m_syncing);

    TextFileEditor *source = m_pendingSource.data();
    for (const auto &widget : m_widgets.value(key))
    {
        if (widget.isNull() || widget == source)
            continue;
        // 选区（anchor/position 两处）在替换前后保持，undo 栈由局部替换保住。
        const QTextCursor before = widget->textCursor();
        const int anchor = before.anchor();
        const int position = before.position();
        {
            QSignalBlocker blocker(widget.data());
            widget->applyModelText(input->text());
        }
        const qsizetype limit = qMax<qsizetype>(0, widget->document()->characterCount() - 1);
        QTextCursor restored(widget->document());
        restored.setPosition(qMin(anchor, limit));
        restored.setPosition(qMin(position, limit), QTextCursor::KeepAnchor);
        widget->setTextCursor(restored);
        widget->setModelDirty(input->isDirty());
    }
    m_pendingKey.clear();
    m_pendingSource.clear();
}

bool TextEditorProvider::isTextMime(const QString &mime)
{
    if (mime.isEmpty())
        return false;
    const QMimeType type = QMimeDatabase().mimeTypeForName(mime);
    if (!type.isValid())
        return false;
    // JSON/XML/YAML 在多数系统 mime 库里不继承 text/plain，按纯文本打开需显式放行。
    return type.inherits(QStringLiteral("text/plain")) || mime.startsWith(QStringLiteral("text/")) ||
           mime == QStringLiteral("application/json") || mime == QStringLiteral("application/xml") ||
           mime == QStringLiteral("application/x-yaml");
}

} // namespace nextpilot::plotscope::workbench::files
