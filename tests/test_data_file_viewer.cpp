// 数据文件只读查看器验收：
//   1. canOpen 按后缀裁决（有解析器才接管，file: 形式与裸路径同口径）；
//   2. 真实 CSV 打开后表格非空，列数 = schema 列数 + 时间列；
//   3. 同路径多页共用一份解析结果，页签全关后缓存归零；
//   4. 只读：provider readonly + 表格禁编辑。

#include "doctest/doctest.h"

#include "DataFileViewerProvider.h"
#include "DataTableModel.h"

#include <QApplication>
#include <QFile>
#include <QFileInfo>
#include <QTableView>
#include <QTemporaryDir>

namespace {

using namespace nextpilot::plotscope;

QApplication &app()
{
    static int argc = 1;
    static char arg0[] = "ps_test_data_file_viewer";
    static char *argv[] = {arg0, nullptr};
    static QApplication instance(argc, argv);
    return instance;
}

QString fixture(const QString &name) { return QString::fromUtf8(PS_TEST_FIXTURE_DIR) + QLatin1Char('/') + name; }

workbench::IResourceEditorInput makeRef(const QString &resource)
{
    workbench::IResourceEditorInput ref;
    ref.resource = resource;
    ref.mime = QStringLiteral("text/plain");
    ref.label = QFileInfo(resource).fileName();
    return ref;
}

data::DataTableModel *modelOf(QWidget *view)
{
    auto *table = view ? view->findChild<QTableView *>() : nullptr;
    return table ? qobject_cast<data::DataTableModel *>(table->model()) : nullptr;
}

} // namespace

TEST_CASE("data file viewer: canOpen 按后缀裁决")
{
    app();
    data::DataFileViewerProvider provider;

    // 有解析器的后缀才接管。
    CHECK(provider.canOpen(makeRef(fixture(QStringLiteral("demo_flight.csv")))));
    CHECK(provider.canOpen(makeRef(fixture(QStringLiteral("demo_flight.ulg")))));

    // 同一份字节换个后缀名：后缀决定解析器，不看文件内容。
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    const QString ulog = tmp.filePath(QStringLiteral("demo_params.ulog"));
    REQUIRE(QFile::copy(fixture(QStringLiteral("demo_params.ulg")), ulog));
    CHECK(provider.canOpen(makeRef(ulog)));

    // file: 形式与裸路径同口径。
    CHECK(provider.canOpen(makeRef(QStringLiteral("file:///") + fixture(QStringLiteral("demo_flight.csv")))));

    // 无解析器后缀、不存在的文件、非本地资源一律不接管。
    CHECK_FALSE(provider.canOpen(makeRef(fixture(QStringLiteral("layout_one_page.psl")))));
    CHECK_FALSE(provider.canOpen(makeRef(tmp.filePath(QStringLiteral("note.txt")))));
    CHECK_FALSE(provider.canOpen(makeRef(tmp.filePath(QStringLiteral("missing.csv")))));
    CHECK_FALSE(provider.canOpen(makeRef(QStringLiteral("untitled:未命名"))));
}

TEST_CASE("data file viewer: 真实 CSV 打开后表格非空且只读")
{
    app();
    data::DataFileViewerProvider provider;

    QWidget *view = provider.createEditor(makeRef(fixture(QStringLiteral("demo_flight.csv"))), nullptr);
    REQUIRE(view != nullptr);

    auto *model = modelOf(view);
    REQUIRE(model != nullptr);
    CHECK(model->rowCount() > 0);
    CHECK(model->columnCount() > 1); // 时间列 + 至少一列数据
    CHECK(model->headerData(0, Qt::Horizontal, Qt::DisplayRole).toString().startsWith(QStringLiteral("时间")));
    CHECK_FALSE(model->index(0, 0).data().toString().isEmpty());

    auto *table = view->findChild<QTableView *>();
    REQUIRE(table != nullptr);
    CHECK(table->editTriggers() == QAbstractItemView::NoEditTriggers);
    CHECK(provider.readonly());
    CHECK(provider.isDirty() == false);

    // 页签销毁即释放：缓存条目随之归零。
    CHECK(provider.cachedCount() == 1);
    delete view;
    CHECK(provider.cachedCount() == 0);
}

TEST_CASE("data file viewer: 同路径多页共用一份解析结果")
{
    app();
    data::DataFileViewerProvider provider;
    const auto ref = makeRef(fixture(QStringLiteral("demo_flight.csv")));

    QWidget *first = provider.createEditor(ref, nullptr);
    QWidget *second = provider.createEditor(ref, nullptr);
    REQUIRE(first != nullptr);
    REQUIRE(second != nullptr);

    CHECK(provider.parseCount() == 1); // 第二次是复用，不重复解析
    CHECK(provider.cachedCount() == 1);

    auto *firstModel = modelOf(first);
    auto *secondModel = modelOf(second);
    REQUIRE(firstModel != nullptr);
    REQUIRE(secondModel != nullptr);
    CHECK(firstModel->rowCount() == secondModel->rowCount());

    delete first;
    CHECK(provider.cachedCount() == 1); // 还有一页在用

    delete second;
    CHECK(provider.cachedCount() == 0);

    // 全关后再打开：数据集已释放，重新解析。
    QWidget *third = provider.createEditor(ref, nullptr);
    REQUIRE(third != nullptr);
    CHECK(provider.parseCount() == 2);
    delete third;
}

TEST_CASE("data file viewer: 读不到文件时不建页")
{
    app();
    data::DataFileViewerProvider provider;

    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    const QString missing = tmp.filePath(QStringLiteral("missing.csv"));

    CHECK(provider.createEditor(makeRef(missing), nullptr) == nullptr);
    CHECK(provider.cachedCount() == 0);
    CHECK_FALSE(provider.lastError().isEmpty());
}