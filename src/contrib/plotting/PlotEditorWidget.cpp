#include "PlotEditorWidget.h"

#include "PlotDocument.h"
#include "fastplot/Axes.h"
#include "fastplot/Figure.h"
#include "fastplot/Line.h"
#include "fastplot/PlotData.h"
#include "platform/theme/common/themeService.h"

#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSplitter>
#include <QTextEdit>
#include <QToolBar>
#include <QVBoxLayout>
#include <QtMath>

namespace nextpilot::plotscope::plot {
namespace {

QJsonObject defaultDocument()
{
    QJsonObject canvas;
    canvas.insert(QStringLiteral("id"), QStringLiteral("c1"));
    canvas.insert(QStringLiteral("viewType"), QStringLiteral("timeseries"));
    canvas.insert(QStringLiteral("title"), QStringLiteral("示例曲线"));
    QJsonArray channels;
    channels.append(QStringLiteral("demo.t"));
    channels.append(QStringLiteral("demo.y"));
    canvas.insert(QStringLiteral("channels"), channels);

    QJsonObject root;
    root.insert(QStringLiteral("kind"), QStringLiteral("canvas"));
    root.insert(QStringLiteral("canvas"), canvas);

    QJsonObject page;
    page.insert(QStringLiteral("id"), QStringLiteral("p1"));
    page.insert(QStringLiteral("title"), QStringLiteral("页 1"));
    page.insert(QStringLiteral("root"), root);

    QJsonArray pages;
    pages.append(page);

    QJsonObject doc;
    doc.insert(QStringLiteral("version"), 1);
    doc.insert(QStringLiteral("name"), QStringLiteral("新绘图"));
    doc.insert(QStringLiteral("pages"), pages);
    return doc;
}

} // namespace

PlotEditorWidget::PlotEditorWidget(nextpilot::plotscope::workbench::IThemeService *theme,
                                   const nextpilot::plotscope::workbench::IResourceEditorInput &ref, QWidget *parent)
    : QWidget(parent), m_theme(theme), m_ref(ref)
{
    auto *root = new QVBoxLayout(this);

    auto *toolbar = new QToolBar(this);
    auto *newAction = toolbar->addAction(QStringLiteral("新建"));
    auto *openAction = toolbar->addAction(QStringLiteral("打开"));
    m_saveButton = toolbar->addAction(QStringLiteral("保存"));
    auto *validateAction = toolbar->addAction(QStringLiteral("校验"));
    auto *previewAction = toolbar->addAction(QStringLiteral("预览"));
    root->addWidget(toolbar);

    m_split = new QSplitter(Qt::Horizontal, this);

    auto *left = new QWidget(m_split);
    auto *leftLayout = new QVBoxLayout(left);
    leftLayout->addWidget(new QLabel(QStringLiteral("绘图文档 JSON"), left));
    m_editor = new QPlainTextEdit(left);
    leftLayout->addWidget(m_editor);
    m_split->addWidget(left);

    auto *right = new QWidget(m_split);
    auto *rightLayout = new QVBoxLayout(right);
    m_validation = new QTextEdit(right);
    m_validation->setReadOnly(true);
    m_validation->setMaximumHeight(90);
    rightLayout->addWidget(m_validation);
    m_figure = new fastplot::Figure(right);
    rightLayout->addWidget(m_figure, 1);
    m_split->addWidget(right);
    m_split->setStretchFactor(0, 1);
    m_split->setStretchFactor(1, 2);
    root->addWidget(m_split, 1);

    m_sampleX.resize(64);
    m_sampleY.resize(64);
    for (int i = 0; i < 64; ++i)
    {
        const double x = i / 63.0 * 10.0;
        m_sampleX[i] = x;
        m_sampleY[i] = qSin(x);
    }

    connect(newAction, &QAction::triggered, this, &PlotEditorWidget::onNew);
    connect(openAction, &QAction::triggered, this, &PlotEditorWidget::onOpen);
    connect(m_saveButton, &QAction::triggered, this, [this]() { onSave(); });
    connect(validateAction, &QAction::triggered, this, &PlotEditorWidget::onValidate);
    connect(previewAction, &QAction::triggered, this, &PlotEditorWidget::onPreview);
    connect(m_editor, &QPlainTextEdit::textChanged, this, &PlotEditorWidget::onTextChanged);

    applyTheme();
    if (m_theme)
        m_themeConnection = m_theme->onDidChangeTheme([this](const QString &) { applyTheme(); });

    loadFrom(m_ref.resource);
    onPreview();
}

PlotEditorWidget::~PlotEditorWidget() { disconnect(m_themeConnection); }

void PlotEditorWidget::applyTheme()
{
    if (!m_theme)
        return;
    const QColor background = m_theme->color(QStringLiteral("editor.background"));
    const QColor foreground = m_theme->color(QStringLiteral("editor.foreground"));
    const QColor dim = m_theme->color(QStringLiteral("descriptionForeground"));
    const QColor grid = m_theme->color(QStringLiteral("tree.indentGuidesStroke"));

    m_editor->setStyleSheet(QStringLiteral("QPlainTextEdit{background:%1;color:%2;border:1px solid %3;}")
                                .arg(background.name(), foreground.name(), grid.name()));
    m_validation->setStyleSheet(QStringLiteral("QTextEdit{background:%1;color:%2;border:1px solid %3;}")
                                    .arg(background.name(), dim.name(), grid.name()));
    if (m_figure && m_figure->axes())
        m_figure->axes()->setBackground(background);
}

QJsonObject PlotEditorWidget::currentDocument(QString *err) const
{
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(m_editor->toPlainText().toUtf8(), &parseError);
    if (parseError.error != QJsonParseError::NoError)
    {
        if (err)
            *err = parseError.errorString();
        return QJsonObject();
    }
    if (!doc.isObject())
    {
        if (err)
            *err = QStringLiteral("根节点必须是对象");
        return QJsonObject();
    }
    return doc.object();
}

void PlotEditorWidget::markDirty(bool dirty)
{
    if (m_dirty == dirty)
        return;
    m_dirty = dirty;
    if (m_dirtyCallback)
        m_dirtyCallback(dirty);
}

void PlotEditorWidget::onTextChanged() { markDirty(true); }

void PlotEditorWidget::onNew()
{
    m_editor->setPlainText(QString::fromUtf8(QJsonDocument(defaultDocument()).toJson(QJsonDocument::Indented)));
    markDirty(true);
    onPreview();
}

void PlotEditorWidget::onOpen()
{
    const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("打开绘图文档"), QString(),
                                                      QStringLiteral("Plot Document (*.psplot);;JSON (*.json)"));
    if (path.isEmpty())
        return;
    loadFrom(path);
    markDirty(false);
}

void PlotEditorWidget::onSave()
{
    if (save())
        m_validation->setPlainText(QStringLiteral("已保存：%1").arg(m_ref.resource));
}

void PlotEditorWidget::onValidate()
{
    QString err;
    const QJsonObject doc = currentDocument(&err);
    if (!err.isEmpty())
    {
        m_validation->setPlainText(QStringLiteral("JSON 解析失败：%1").arg(err));
        return;
    }
    const PlotDocumentSpec spec = PlotDocumentSpec::fromJson(doc);
    if (spec.pages.isEmpty())
    {
        m_validation->setPlainText(QStringLiteral("校验失败：文档没有页"));
        return;
    }
    int canvasCount = 0;
    for (const PlotPageSpec &page : spec.pages)
        if (!page.root.isCanvas && page.root.children.isEmpty())
        {
            m_validation->setPlainText(QStringLiteral("校验失败：页「%1」布局为空").arg(page.title));
            return;
        }
        else
        {
            ++canvasCount;
        }
    m_validation->setPlainText(
        QStringLiteral("校验通过：%1 页，%2 个布局节点").arg(spec.pages.size()).arg(canvasCount));
}

void PlotEditorWidget::onPreview()
{
    QString err;
    const QJsonObject doc = currentDocument(&err);
    if (!err.isEmpty())
    {
        m_validation->setPlainText(QStringLiteral("无法预览：%1").arg(err));
        return;
    }
    renderDocument(doc);
}

void PlotEditorWidget::renderDocument(const QJsonObject &doc)
{
    // ArrayData 是非拥有视图，曲线只存裸指针：数据必须存活到 Figure 析构。
    // 先预留容量（最多 16 页），保证后续 append 不触发 QVector 扩容搬家，
    // 否则已挂到曲线上的 &m_curveData[i] 会失效。
    m_curveData.clear();
    m_curveData.reserve(16);

    if (m_figure->axesCount() == 0)
        m_figure->addAxes();

    const QJsonArray pages = doc.value(QStringLiteral("pages")).toArray();
    int index = 0;
    for (const QJsonValue &value : pages)
    {
        const QJsonObject root = value.toObject().value(QStringLiteral("root")).toObject();
        QJsonObject canvas;
        if (root.value(QStringLiteral("kind")).toString() == QStringLiteral("canvas"))
            canvas = root.value(QStringLiteral("canvas")).toObject();
        fastplot::Axes *axes = (index == 0) ? m_figure->axes() : m_figure->addAxes();
        renderCanvas(axes, canvas, index);
        ++index;
        if (index >= 16)
            break;
    }
    for (int i = 0; i < m_figure->axesCount(); ++i)
        m_figure->axesAt(i)->replot();
}

void PlotEditorWidget::renderCanvas(fastplot::Axes *axes, const QJsonObject &canvas, int index)
{
    if (!axes)
        return;
    const QString title = canvas.value(QStringLiteral("title")).toString();
    axes->setTitle(title.isEmpty() ? QStringLiteral("画布 %1").arg(index + 1) : title);
    axes->setGridVisible(true);
    axes->setBoxVisible(true);

    axes->clearCurves();
    const QColor ink = m_theme ? m_theme->color(QStringLiteral("charts.foreground")) : QColor(0x4f, 0xc3, 0xff);
    m_curveData.append(fastplot::ArrayData(m_sampleX.constData(), m_sampleY.constData(), m_sampleX.size(),
                                           static_cast<quint64>(index) + 1));
    axes->plot(fastplot::Line::fromData(&m_curveData.last(), ink, 1.6));
    axes->autoScale();
}

bool PlotEditorWidget::dirty() const { return m_dirty; }

bool PlotEditorWidget::save()
{
    QString err;
    currentDocument(&err);
    if (!err.isEmpty())
        return false;
    return writeTo(m_ref.resource);
}

bool PlotEditorWidget::saveAs(const nextpilot::plotscope::workbench::IResourceEditorInput &ref)
{
    if (!writeTo(ref.resource))
        return false;
    m_ref = ref;
    markDirty(false);
    return true;
}

bool PlotEditorWidget::writeTo(const QString &path)
{
    if (path.isEmpty())
        return false;
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(m_editor->toPlainText().toUtf8(), &parseError);
    if (parseError.error != QJsonParseError::NoError)
        return false;
    file.write(doc.toJson(QJsonDocument::Indented));
    markDirty(false);
    return true;
}

void PlotEditorWidget::loadFrom(const QString &path)
{
    QFile file(path);
    QByteArray content;
    if (file.open(QIODevice::ReadOnly))
        content = file.readAll();
    if (content.isEmpty())
        content = QJsonDocument(defaultDocument()).toJson(QJsonDocument::Indented);
    m_editor->setPlainText(QString::fromUtf8(content));
    markDirty(false);
}

} // namespace nextpilot::plotscope::plot
