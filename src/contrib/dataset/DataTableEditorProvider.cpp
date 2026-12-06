#include "DataTableEditorProvider.h"

#include "DataService.h"
#include "DataTableModel.h"
#include "Dataset.h"
#include "DatasetRegistry.h"

#include <QHeaderView>
#include <QTableView>
#include <QUrl>

namespace nextpilot::plotscope::data {

namespace {
constexpr const char *kScheme = "dataset";
constexpr const char *kMime = "application/x-dataset-table";

// dataset:/<id>/<table> → {id, table}；无法解析返回 false。
// 用 path 承载 id（不用 host）：QUrl 会把纯数字 host("1") 规范化成 IP("0.0.0.1")，
// 导致 host().toInt() 失败——这是 URI 格式的真实坑，故 id 一律走 path。
bool parseRef(const nextpilot::plotscope::workbench::IResourceEditorInput &ref, int *id, QString *table)
{
    const QUrl url(ref.resource);
    if (url.scheme() != QLatin1String(kScheme))
        return false;
    QString body = url.path();
    while (body.startsWith(QLatin1Char('/')))
        body.remove(0, 1);
    const int slash = body.indexOf(QLatin1Char('/'));
    if (slash <= 0)
        return false;
    bool ok = false;
    const int parsedId = body.left(slash).toInt(&ok);
    if (!ok)
        return false;
    const QString parsedTable = body.mid(slash + 1);
    if (parsedTable.isEmpty())
        return false;
    *id = parsedId;
    *table = parsedTable;
    return true;
}
} // namespace

bool DataTableEditorProvider::canOpen(const nextpilot::plotscope::workbench::IResourceEditorInput &ref) const
{
    if (ref.mime == QLatin1String(kMime))
        return true;
    int id = 0;
    QString table;
    return parseRef(ref, &id, &table);
}

QWidget *DataTableEditorProvider::createEditor(const nextpilot::plotscope::workbench::IResourceEditorInput &ref,
                                               QWidget *parent)
{
    int id = 0;
    QString table;
    if (!parseRef(ref, &id, &table))
        return nullptr;
    auto *service = dataService();
    if (!service)
        return nullptr;
    const dataset::Dataset *ds = service->datasets().get(id);
    if (!ds || !ds->table(table))
        return nullptr;

    auto *view = new QTableView(parent);
    auto *model = new DataTableModel(view);
    model->setDataset(ds, table);
    view->setModel(model);
    view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    view->horizontalHeader()->setStretchLastSection(true);
    view->verticalHeader()->hide();

    // 悬垂指针防护：model 只持有 registry 里 Dataset 的裸指针（只读快照）。
    // registry 移除/清空该数据集时先解绑 model，避免 table 指针悬垂导致 UAF。
    // context 用 model 本身：视图销毁后连接自动断开，不留悬垂 lambda。
    QObject::connect(&service->datasets(), &dataset::DatasetRegistry::datasetRemoved, model,
                     [model, id](dataset::DatasetId removed) {
                         if (removed == id)
                             model->setDataset(nullptr, QString());
                     });
    // 中枢整体销毁（dispose/关停）时 registry 直接析构、不发 datasetRemoved；
    // 追加 destroyed 解绑，避免 model 持有已进入析构的 Dataset 裸指针。
    QObject::connect(&service->datasets(), &QObject::destroyed, model,
                     [model](QObject *) { model->setDataset(nullptr, QString()); });

    m_editors.insert(ref.resource, view); // QPointer 值：视图销毁自动置空，不留悬垂
    return view;
}

bool DataTableEditorProvider::save(const nextpilot::plotscope::workbench::IResourceEditorInput &) { return true; }

bool DataTableEditorProvider::saveAs(const nextpilot::plotscope::workbench::IResourceEditorInput &) { return true; }

void DataTableEditorProvider::setDirtyCallback(std::function<void(bool)> callback) { Q_UNUSED(callback); }

} // namespace nextpilot::plotscope::data
