#include "DataFileViewerProvider.h"

#include "DataTableModel.h"
#include "Dataset.h"
#include "ParserService.h"
#include "ps_parser_spi.h"

#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QHeaderView>
#include <QTableView>
#include <QWidget>

namespace nextpilot::plotscope::data {

namespace {

// 把 SPI 批转成 Dataset::appendFrame：与 IngestPipeline::onFrameBatch 同构，
// 但产出落到本查看器自己的临时 Dataset，不经仓库、不占源 id、不进数据源树。
int32_t feedBatch(void *ctx, const PsFrameBatch *batch)
{
    auto *ds = static_cast<nextpilot::plotscope::dataset::Dataset *>(ctx);
    if (!ds || !batch || batch->rows == 0)
        return 0;

    QVector<nextpilot::plotscope::dataset::FrameColumn> cols;
    cols.reserve(static_cast<int>(batch->columns));
    for (quint32 i = 0; i < batch->columns; ++i)
    {
        const PsFrameColumn &c = batch->column_data[i];
        nextpilot::plotscope::dataset::FrameColumn fc;
        fc.name = QString::fromUtf8(c.name ? c.name : "");
        fc.unit = QString::fromUtf8(c.unit ? c.unit : "");
        fc.type = static_cast<nextpilot::plotscope::dataset::ValueType>(static_cast<int>(c.type));
        fc.values = c.values;
        fc.nulls = c.nulls;
        cols.append(fc);
    }
    const QString table = QString::fromUtf8(batch->table ? batch->table : "table");
    QString err;
    if (!ds->appendFrame(table, batch->time_ns, static_cast<int>(batch->rows), cols, &err))
        return -1;
    return 0;
}

QString suffixOf(const QString &path) { return QFileInfo(path).suffix().toLower(); }

// 按后缀找已登记解析器，把文件字节经统一 SPI 路径喂进临时 Dataset。
// CSV / ULog / 任何带解析器的格式都走这条路，查看器自身零格式知识。
bool loadViaParser(const QString &path, nextpilot::plotscope::dataset::Dataset &ds, QString &err)
{
    const QString dotSuffix = QStringLiteral(".") + suffixOf(path);
    const parser::ParserEntry *entry = parser::ParserService::findByExtension(dotSuffix);
    if (!entry || !entry->vtable || !entry->vtable->feed)
    {
        err = QStringLiteral("没有可用的解析器（后缀 %1）").arg(dotSuffix);
        return false;
    }

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
    {
        err = QStringLiteral("无法打开文件：%1").arg(path);
        return false;
    }
    const QByteArray bytes = file.readAll();

    const PsParserVtable *vt = entry->vtable;
    void *ctx = vt->create ? vt->create() : nullptr;
    if (!ctx)
    {
        err = QStringLiteral("解析器实例创建失败：%1").arg(QString::fromUtf8(entry->info.id));
        return false;
    }

    PsParserSink sink{};
    sink.ctx = &ds;
    sink.frame_batch = &feedBatch;
    PsError perr{};

    int32_t rc = vt->feed(ctx, reinterpret_cast<const uint8_t *>(bytes.constData()), static_cast<quint32>(bytes.size()),
                          &sink, &perr);
    if (rc == 0 && vt->finish)
        rc = vt->finish(ctx, &sink, &perr);
    if (vt->destroy)
        vt->destroy(ctx);

    if (rc != 0)
    {
        err = QStringLiteral("解析失败（%1）：%2")
                  .arg(QString::fromUtf8(entry->info.id), QString::fromUtf8(perr.message));
        return false;
    }
    ds.refreshSchema();
    return true;
}

} // namespace

DataFileViewerProvider::DataFileViewerProvider() = default;
DataFileViewerProvider::~DataFileViewerProvider() = default;

bool DataFileViewerProvider::canOpen(const workbench::IResourceEditorInput &ref) const
{
    if (ref.mime == QLatin1String("application/x-data-file-viewer"))
        return true;
    const QString s = suffixOf(ref.resource);
    return parser::ParserService::findByExtension(QStringLiteral(".") + s) != nullptr;
}

QWidget *DataFileViewerProvider::createEditor(const workbench::IResourceEditorInput &ref, QWidget *parent)
{
    const QString path = ref.resource;

    // 同一文件开第二页时复用已有 Dataset：若重建会替换 shared_ptr，
    // 第一页 model 仍持旧裸指针 → UAF。复用也省去二次解析。
    auto ds = m_contexts.contains(path) ? m_contexts.value(path).dataset : nullptr;
    if (!ds)
    {
        ds = std::make_shared<nextpilot::plotscope::dataset::Dataset>(
            nextpilot::plotscope::dataset::Dataset::create(QFileInfo(path).fileName(), QFileInfo(path).suffix()));

        QString err;
        if (!loadViaParser(path, *ds, err) || ds->tableNames().isEmpty())
        {
            // 返回 nullptr = 打不开，工作台据此提示；细节写 qWarning 便于诊断。
            qWarning() << "[DataFileViewer] 打开失败：" << path << err;
            return nullptr;
        }
        // 临时 Dataset 按 resource 键持有，生命周期盖过 model（DataTableModel 借用指针）。
        m_contexts.insert(path, ViewContext{ds});
    }

    auto *view = new QTableView(parent);
    auto *model = new DataTableModel(view);
    model->setDataset(ds.get(), ds->tableNames().first());
    view->setModel(model);
    view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    view->horizontalHeader()->setStretchLastSection(true);
    view->verticalHeader()->hide();
    return view;
}

} // namespace nextpilot::plotscope::data
