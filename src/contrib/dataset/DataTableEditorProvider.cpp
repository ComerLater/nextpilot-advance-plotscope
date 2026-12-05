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

// dataset://<id>/<table> → {id, table}；无法解析返回 false。
bool parseRef(const nextpilot::plotscope::workbench::IResourceEditorInput &ref, int *id, QString *table)
{
    const QUrl url(ref.resource);
    if (url.scheme() != QLatin1String(kScheme))
        return false;
    bool ok = false;
    const int parsedId = url.host().toInt(&ok);
    if (!ok)
        return false;
    QString parsedTable = url.path();
    while (parsedTable.startsWith(QLatin1Char('/')))
        parsedTable.remove(0, 1);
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
    m_editors.insert(ref.resource, view);
    return view;
}

bool DataTableEditorProvider::save(const nextpilot::plotscope::workbench::IResourceEditorInput &) { return true; }

bool DataTableEditorProvider::saveAs(const nextpilot::plotscope::workbench::IResourceEditorInput &) { return true; }

void DataTableEditorProvider::setDirtyCallback(std::function<void(bool)> callback) { Q_UNUSED(callback); }

} // namespace nextpilot::plotscope::data
