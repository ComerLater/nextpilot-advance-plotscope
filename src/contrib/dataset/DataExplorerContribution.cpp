#include "DataExplorerContribution.h"

#include "DataService.h"
#include "Dataset.h"
#include "DatasetRegistry.h"
#include "platform/commands/common/commands.h"
#include "workbench/common/contributions.h"
#include "workbench/common/views.h"
#include "workbench/services/editor/common/editorService.h"
#include "workbench/services/extensions/common/extensionContributions.h"

#include <QHeaderView>
#include <QStandardItemModel>
#include <QTreeView>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>

#include <memory>

namespace nextpilot::plotscope::contrib::data {

namespace {

constexpr const char *kOwner = "core.dataExplorer";
constexpr const char *kActivityId = "workbench.view.data";
constexpr const char *kContainerId = "workbench.data";
constexpr const char *kViewId = "workbench.data.datasetTree";
constexpr const char *kCmdOpenTable = "data.table.open";

nextpilot::plotscope::workbench::IViewContainer activityContainer()
{
    nextpilot::plotscope::workbench::IViewContainer c;
    c.id = QString::fromLatin1(kActivityId);
    c.title = QStringLiteral("数据");
    c.area = QStringLiteral("activitybar");
    c.icon = QStringLiteral("database");
    c.order = 1;
    c.panelTypes << QString::fromLatin1(kViewId);
    c.ribbonPage = QStringLiteral("ribbon.page.data");
    return c;
}

nextpilot::plotscope::workbench::IViewContainer sidebarContainer()
{
    nextpilot::plotscope::workbench::IViewContainer c;
    c.id = QString::fromLatin1(kContainerId);
    c.title = QStringLiteral("数据集");
    c.area = QStringLiteral("sidebar");
    c.icon = QStringLiteral("database");
    c.order = 1;
    return c;
}

nextpilot::plotscope::workbench::IView datasetTree()
{
    nextpilot::plotscope::workbench::IView v;
    v.id = QString::fromLatin1(kViewId);
    v.name = QStringLiteral("数据集");
    v.container = QString::fromLatin1(kContainerId);
    v.icon = QStringLiteral("database");
    v.order = 0;
    return v;
}

nextpilot::plotscope::workbench::IExtensionContributions declaredViews()
{
    nextpilot::plotscope::workbench::IExtensionContributions doc;
    doc.owner = QString::fromLatin1(kOwner);
    doc.viewContainers << activityContainer() << sidebarContainer();
    doc.views << datasetTree();
    return doc;
}

// 打开数据集的第一张表到数据表格编辑器。
int openDatasetTable(int id, const QString &table, nextpilot::plotscope::workbench::IEditorService *editors)
{
    auto *service = nextpilot::plotscope::data::dataService();
    if (!service || !editors || !service->datasets().get(id))
        return -1;
    nextpilot::plotscope::workbench::IResourceEditorInput ref;
    ref.resource = QStringLiteral("dataset:/%1/%2").arg(id).arg(QString::fromLatin1(QUrl::toPercentEncoding(table)));
    ref.mime = QStringLiteral("application/x-dataset-table");
    ref.label = service->datasets().get(id)->name();
    editors->openEditor(QStringLiteral("workbench.editor.dataTable"), ref);
    return id;
}

// 数据集树 widget：从进程级数据中枢读 datasets，双击数据集节点打开表格。
class DataSetTreeWidget : public QWidget
{
public:
    DataSetTreeWidget(nextpilot::plotscope::workbench::IEditorService *editors, QWidget *parent)
        : QWidget(parent), m_editors(editors), m_model(new QStandardItemModel(this))
    {
        auto *tree = new QTreeView(this);
        tree->setModel(m_model);
        tree->header()->hide();
        auto *layout = new QVBoxLayout(this);
        layout->addWidget(tree);
        setLayout(layout);
        rebuild();
        connect(tree, &QTreeView::doubleClicked, this, &DataSetTreeWidget::onDoubleClicked);
        // 数据在运行期增删，树随数据中枢变化重建；context 用本 widget，销毁自动断连。
        auto *service = nextpilot::plotscope::data::dataService();
        if (service)
        {
            auto *registry = &service->datasets();
            connect(registry, &dataset::DatasetRegistry::datasetAdded, this, [this](dataset::DatasetId) { rebuild(); });
            connect(registry, &dataset::DatasetRegistry::datasetRemoved, this,
                    [this](dataset::DatasetId) { rebuild(); });
        }
    }

    void rebuild()
    {
        m_model->clear();
        auto *service = nextpilot::plotscope::data::dataService();
        if (!service)
            return;
        auto *root = m_model->invisibleRootItem();
        for (const auto id : service->datasets().ids())
        {
            const auto *ds = service->datasets().get(id);
            if (!ds)
                continue;
            auto *item = new QStandardItem(QStringLiteral("#%1 %2").arg(id).arg(ds->name()));
            item->setData(id, Qt::UserRole);
            for (const QString &table : ds->tableNames())
            {
                auto *child = new QStandardItem(table);
                child->setData(id, Qt::UserRole);
                child->setData(table, Qt::UserRole + 1);
                item->appendRow(child);
            }
            root->appendRow(item);
        }
    }

private:
    void onDoubleClicked(const QModelIndex &index)
    {
        if (!index.isValid())
            return;
        const int id = m_model->data(index, Qt::UserRole).toInt();
        const QString table = m_model->data(index, Qt::UserRole + 1).toString();
        auto *service = nextpilot::plotscope::data::dataService();
        if (!service || !service->datasets().get(id))
            return;
        const QString useTable = table.isEmpty() ? service->datasets().get(id)->tableNames().value(0) : table;
        if (!useTable.isEmpty())
            openDatasetTable(id, useTable, m_editors);
    }

    nextpilot::plotscope::workbench::IEditorService *m_editors = nullptr;
    QStandardItemModel *m_model = nullptr;
};

} // namespace

DataExplorerContribution::DataExplorerContribution(const ServicesAccessor &accessor)
{
    using namespace nextpilot::plotscope;
    m_declarations = &workbench::viewsRegistry();
    m_providers = accessor.get(workbench::Extensions::ViewProviderService);
    m_commands = accessor.get(workbench::Extensions::CommandService);
    m_editors = accessor.get(workbench::Extensions::EditorService);
    if (!m_providers || !m_editors)
    {
        rollback();
        return;
    }

    const auto doc = declaredViews();
    if (!m_declarations->validate(doc, QString::fromLatin1(kOwner)))
    {
        rollback();
        return;
    }
    m_declarations->declare(doc, QString::fromLatin1(kOwner));

    // 值捕获 m_editors：视图 widget 生命周期可能长于本贡献，lambda 不捕获 this。
    auto *editors = m_editors;
    m_viewRegistration = m_providers->registerProvider(
        QString::fromLatin1(kViewId),
        [editors](workbench::Workbench &, commands::ICommandService &, QWidget *parent) {
            return new DataSetTreeWidget(editors, parent);
        },
        QString::fromLatin1(kOwner));
    if (!m_viewRegistration)
    {
        rollback();
        return;
    }

    // data.table.open：按 id/table 打开表格，供命令面板/脚本/树双击共用。
    auto handler = [this](const QVariantMap &args) -> QVariant {
        const int id = args.value(QStringLiteral("id")).toInt();
        const QString table = args.value(QStringLiteral("table")).toString();
        auto *service = nextpilot::plotscope::data::dataService();
        if (!service || !service->datasets().get(id))
            return QVariant(false);
        const QString useTable = table.isEmpty() ? service->datasets().get(id)->tableNames().value(0) : table;
        return QVariant(openDatasetTable(id, useTable, m_editors) >= 0);
    };
    m_openCommand =
        commands::commandsRegistry().registerCommand(QString::fromLatin1(kCmdOpenTable), std::move(handler));
    m_registered = true;
}

DataExplorerContribution::~DataExplorerContribution() { unregister(); }

void DataExplorerContribution::dispose() { unregister(); }

void DataExplorerContribution::unregister()
{
    if (!m_registered)
        return;
    m_registered = false;
    m_openCommand.reset();
    m_viewRegistration.reset();
    rollback();
}

void DataExplorerContribution::rollback()
{
    if (m_declarations)
        m_declarations->undeclare(QString::fromLatin1(kOwner));
    if (m_providers)
        m_providers->unregisterOwner(QString::fromLatin1(kOwner));
    m_declarations = nullptr;
    m_providers = nullptr;
}

} // namespace nextpilot::plotscope::contrib::data

namespace {

// 静态自注册 TU：对位 VSCode 模块副作用导入（noexcept + make_unique().release()）。
struct DataExplorerContributionRegistrar
{
    DataExplorerContributionRegistrar() noexcept
    {
        using namespace nextpilot::plotscope;
        workbench::registerWorkbenchContribution2(
            QStringLiteral("core.dataExplorer"),
            instantiation::SyncDescriptor<workbench::IWorkbenchContribution>(
                [](const instantiation::ServicesAccessor &a) {
                    return std::make_unique<contrib::data::DataExplorerContribution>(a).release();
                }),
            workbench::LifecyclePhase::Starting);
    }
};
[[maybe_unused]] const DataExplorerContributionRegistrar g_dataExplorerContributionRegistered;

} // namespace
