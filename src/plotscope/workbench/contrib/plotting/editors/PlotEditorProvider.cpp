#include "PlotEditorProvider.h"

#include "PlotEditorWidget.h"
#include "base/common/lifecycle.h"
#include "base/common/uri.h"
#include "editor/common/services/resolverService.h"

#include <QApplication>
#include <QPointer>
#include <QStringList>
#include <QTimer>
#include <vector>

namespace nextpilot::plotscope::plot {

namespace {

// untitled 资源（新建未落盘的文档）判定：本仓 resource 是裸 QString，磁盘文件是路径，
// 未命名文档用 scheme 形式承载（对位基准 Schemas.untitled = "untitled"）。
bool isUntitledResource(const QString &resource)
{
    return resource.startsWith(QStringLiteral("untitled:")) || resource.startsWith(QStringLiteral("untitled://"));
}

// dataset 通道经 ITextModelService 解析成虚拟文本文档；snapshot 的 read() 是
// "x,min,max" CSV 投影。绘图侧只认 VSCode 契约，不 include 任何 dataset 头文件。
void appendSnapshot(const editor::ITextSnapshot *snapshot, PlotEditorWidget::ChannelData &out)
{
    if (!snapshot)
        return;
    const QStringList lines = snapshot->read().split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (int i = 1; i < lines.size(); ++i)
    {
        const QStringList cells = lines.at(i).split(QLatin1Char(','));
        if (cells.size() < 3)
            continue;
        bool okX = false;
        bool okMin = false;
        bool okMax = false;
        const double x = cells.at(0).toDouble(&okX);
        const double lo = cells.at(1).toDouble(&okMin);
        const double hi = cells.at(2).toDouble(&okMax);
        if (!okX || !okMin || !okMax)
            continue;
        out.time.append(x);
        out.value.append((lo + hi) * 0.5);
    }
}

PlotEditorWidget::DataProvider makeTextModelDataProvider(editor::ITextModelService *service,
                                                         std::vector<PlotEditorProvider::HeldReference> *references,
                                                         QPointer<PlotEditorWidget> widget)
{
    if (!service || !references)
        return {};
    return [service, references, widget](const QString &origin, const QString &table, const QString &column) {
        PlotEditorWidget::ChannelData out;
        foundation::URI uri;
        if (origin.startsWith(QStringLiteral("file:")) || origin.startsWith(QStringLiteral("stream:")) ||
            origin.startsWith(QStringLiteral("serial:")))
            uri = foundation::URI::parse(origin + QStringLiteral("?table=") + table + QStringLiteral("&column=") +
                                         column);
        else
            uri =
                foundation::URI(QStringLiteral("dataset"), {}, QStringLiteral("/%1/%2/%3").arg(origin, table, column));

        auto ticket = service->createModelReference(uri);
        if (editor::IResolvedTextEditorModel *model = ticket->object())
        {
            // 数据已在内存：Promise 已 settle，直接读快照。
            appendSnapshot(model->createSnapshot().get(), out);
            return out;
        }

        // 资源还没打开：provider 持有借条（否则析构=取消等待），下一轮事件循环重渲染。
        PlotEditorProvider::HeldReference held;
        held.reference = std::shared_ptr<base::IReference<editor::IResolvedTextEditorModel>>(ticket.release());
        held.resolveSubscription = held.reference->onDidResolve()(
            [widget](const base::AsyncResolvedEvent<editor::IResolvedTextEditorModel> &) {
                if (!widget.isNull())
                    QTimer::singleShot(0, widget.data(), [widget] {
                        if (widget)
                            widget->reloadDocument();
                    });
            });
        // 错误终态：借条 onDidReject 的生产订阅者。用 ITextModelService 的
        // createSyntheticDocument 把失败原因包成内存诊断文档，经 ITextSnapshot 读回
        // （Promise 的错误路径也走契约，绘图侧仍不认识 dataset 头文件）。
        held.rejectSubscription = held.reference->onDidReject()([service, widget](const QString &reason) {
            if (widget.isNull() || !service)
                return;
            QString message = reason;
            auto diagnostic = service->createSyntheticDocument(reason, QStringLiteral("plaintext"));
            if (diagnostic)
            {
                if (editor::IResolvedTextEditorModel *model = diagnostic->object())
                    if (std::unique_ptr<editor::ITextSnapshot> snapshot = model->createSnapshot())
                        message = snapshot->read();
            }
            QTimer::singleShot(0, widget.data(), [widget, message] {
                if (widget)
                    widget->setLoadError(message);
            });
        });
        references->push_back(std::move(held));
        return out;
    };
}

} // namespace

PlotEditorProvider::PlotEditorProvider(nextpilot::plotscope::workbench::IThemeService *theme) : m_theme(theme) {}

PlotDocumentInput::PlotDocumentInput(const nextpilot::plotscope::workbench::IResourceEditorInput &ref,
                                     std::function<void(bool)> dirtyCallback, std::shared_ptr<PlotDocument> document)
    : m_ref(ref), m_document(std::move(document)), m_dirtyCallback(std::move(dirtyCallback))
{
    if (m_document)
        m_dirtyListenerId = m_document->addDirtyListener([this](bool dirty) {
            if (m_dirtyCallback)
                m_dirtyCallback(dirty);
        });
}

PlotDocumentInput::~PlotDocumentInput()
{
    if (m_document)
        m_document->removeListener(m_dirtyListenerId);
}

bool PlotDocumentInput::isDirty() const { return m_document && m_document->dirty(); }

nextpilot::plotscope::workbench::EditorInputCapabilities PlotDocumentInput::capabilities() const
{
    // 对位基准 customEditorInput.ts：未落盘资源带 Untitled 能力位，工作台的保存命令据此
    // 走"另存为"（AbstractTextResourceEditorInput.doSave 里 untitled 分支）。
    if (isUntitledResource(m_ref.resource))
        return nextpilot::plotscope::workbench::EditorInputCapabilities::Untitled;
    return nextpilot::plotscope::workbench::EditorInputCapabilities::None;
}

bool PlotDocumentInput::save()
{
    // 保存语义归模型：先驱动各视图的保存前钩子（回写 ADS dockState），再写回当前资源。
    // untitled 资源没有落盘位置（PlotDocument::saveTo 守卫），保存命令因此改为走另存为。
    if (!m_document || m_ref.resource.isEmpty())
        return false;
    m_document->prepareSave();
    if (!m_document->saveTo(m_ref.resource))
        return false;
    m_document->setDirty(false);
    return true;
}

nextpilot::plotscope::workbench::EditorInputPtr
PlotDocumentInput::saveAs(const nextpilot::plotscope::workbench::IResourceEditorInput &ref)
{
    // 对位基准 ICustomEditorModel.saveCustomDocumentAs + EditorInput.saveAs：写到新目标后
    // 返回新资源身份的输入，由 EditorService 替换旧页签；新旧输入共享同一份文档模型。
    if (!m_document || ref.resource.isEmpty())
        return nullptr;
    m_document->prepareSave();
    if (!m_document->saveTo(ref.resource))
        return nullptr;
    m_document->setDirty(false);
    return std::make_shared<PlotDocumentInput>(ref, m_dirtyCallback, m_document);
}

bool PlotEditorProvider::canOpen(const nextpilot::plotscope::workbench::IResourceEditorInput &ref) const
{
    // 依 editorInput.h 契约：canOpen 不是选型依据（选型看 selector），这里不做后缀过滤；
    // 容量/权限判断在 createEditor 内给出可见失败页。
    Q_UNUSED(ref);
    return true;
}

std::shared_ptr<nextpilot::plotscope::workbench::EditorInput>
PlotEditorProvider::createInput(const nextpilot::plotscope::workbench::IResourceEditorInput &ref)
{
    // 对位基准 CustomEditorProvider.createEditorInput：每个资源一份输入（模型句柄）。
    // 同一资源仍有存活输入时复用其模型；全部释放后（weak_ptr 过期）重开重新读盘。
    std::shared_ptr<PlotDocument> document = m_documents.value(ref.resource).lock();
    if (!document)
    {
        document = std::make_shared<PlotDocument>();
        document->loadFrom(ref.resource);
        m_documents.insert(ref.resource, document);
    }
    return std::make_shared<PlotDocumentInput>(ref, m_dirtyCallback, document);
}

QWidget *PlotEditorProvider::createView(const std::shared_ptr<nextpilot::plotscope::workbench::EditorInput> &input,
                                        const nextpilot::plotscope::workbench::IResourceEditorInput &ref,
                                        QWidget *parent)
{
    auto *document = dynamic_cast<PlotDocumentInput *>(input.get());
    if (!document || !document->document())
        return nullptr; // 非本 provider 的输入：拒绝，不落到 static_cast 的 UB
    return createPlotEditor(ref, parent, document->document());
}

QWidget *PlotEditorProvider::createEditor(const nextpilot::plotscope::workbench::IResourceEditorInput &ref,
                                          QWidget *parent)
{
    // 直接 createEditor（无共享输入）：独立模型，从 resource 读盘；与 createInput 路径隔离。
    auto document = std::make_shared<PlotDocument>();
    document->loadFrom(ref.resource);
    return createPlotEditor(ref, parent, document);
}

PlotEditorWidget *PlotEditorProvider::createPlotEditor(const nextpilot::plotscope::workbench::IResourceEditorInput &ref,
                                                       QWidget *parent, const std::shared_ptr<PlotDocument> &document)
{
    auto model = document ? document : std::make_shared<PlotDocument>();
    // 未落盘文档（untitled:）的初始内容：在视图构造前写进模型，取用一次即删。
    if (m_initialDocuments.contains(ref.resource))
    {
        model->assign(m_initialDocuments.take(ref.resource));
        model->setDirty(false);
    }
    auto *editor = new PlotEditorWidget(m_theme, ref, parent, model);
    editor->setContextMenuHandler(m_contextMenuHandler);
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
    else if (auto provider = makeTextModelDataProvider(m_textModelService, &m_modelReferences, editor))
        editor->setDataProvider(std::move(provider));
    if (m_filterOps.valid())
        editor->setFilterOps(m_filterOps);
    // 视图构造时数据注入/初始文档钩子还没挂上：装配完成后按同一份模型重渲染一次。
    editor->reloadDocument();
    m_views[ref.resource].append(editor);
    if (!m_activeEditor)
        m_activeEditor = editor; // 首个 editor 默认激活，Ribbon 命令不至于无对象
    return editor;
}

PlotEditorWidget *PlotEditorProvider::viewForResource(const QString &resource) const
{
    const auto it = m_views.constFind(resource);
    if (it == m_views.constEnd())
        return nullptr;
    for (const QPointer<PlotEditorWidget> &view : it.value())
        if (view && view == m_activeEditor)
            return view.data();
    for (const QPointer<PlotEditorWidget> &view : it.value())
        if (view)
            return view.data();
    return nullptr;
}

bool PlotEditorProvider::save(const nextpilot::plotscope::workbench::IResourceEditorInput &ref)
{
    PlotEditorWidget *view = viewForResource(ref.resource);
    return view && view->save();
}

bool PlotEditorProvider::saveAs(const nextpilot::plotscope::workbench::IResourceEditorInput &ref)
{
    // 兼容口：工作台主路径走 EditorService.saveAs → EditorInput.saveAs。
    // 此口只作用于焦点所在（或唯一打开的）绘图页，不遍历全部编辑器——
    // 否则会把无关文档写到目标路径。
    PlotEditorWidget *target = nullptr;
    QString oldKey;
    QWidget *focus = QApplication::focusWidget();
    int liveViews = 0;
    QString onlyKey;
    for (auto it = m_views.constBegin(); it != m_views.constEnd(); ++it)
    {
        for (const QPointer<PlotEditorWidget> &view : it.value())
        {
            if (!view)
                continue;
            ++liveViews;
            onlyKey = it.key();
            if (focus && (view.data() == focus || view->isAncestorOf(focus)))
            {
                target = view.data();
                oldKey = it.key();
                break;
            }
        }
        if (target)
            break;
    }
    if (!target && liveViews == 1)
    {
        target = viewForResource(onlyKey);
        oldKey = onlyKey;
    }
    if (!target)
    {
        target = m_activeEditor.data();
        for (auto it = m_views.constBegin(); it != m_views.constEnd() && target; ++it)
            if (it.value().contains(target))
                oldKey = it.key();
    }
    if (!target || !target->saveAs(ref))
        return false;
    if (oldKey != ref.resource)
    {
        m_views[oldKey].removeAll(QPointer<PlotEditorWidget>(target));
        m_views[ref.resource].append(target);
    }
    return true;
}

bool PlotEditorProvider::isDirty() const
{
    for (const auto &views : m_views)
        for (const QPointer<PlotEditorWidget> &editor : views)
            if (editor && editor->dirty())
                return true;
    return false;
}

bool PlotEditorProvider::readonly() const { return false; }

void PlotEditorProvider::setDirtyCallback(std::function<void(bool)> callback) { m_dirtyCallback = std::move(callback); }

} // namespace nextpilot::plotscope::plot
