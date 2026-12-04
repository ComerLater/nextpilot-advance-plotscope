// 1TO1-a：IStorageService 契约验收（VSCode platform/storage 对位），后端为 SQLite
// state.vscdb + ItemTable（schema 与基准逐字一致）。
// 自检式（自带 main + CHECK），理由同 test_platform_services：clang-tidy 增量门禁在
// PS_BUILD_TESTS=OFF 下看不到 doctest include 路径。
#include "platform/storage/common/storage.h"
#include "platform/storage/common/storageService.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonObject>
#include <QJsonValue>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QString>
#include <QTemporaryDir>

#include <cstdio>
#include <cstdlib>

#define CHECK(cond)                                                                                                    \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(cond))                                                                                                   \
        {                                                                                                              \
            std::fprintf(stderr, "[FAIL] %s:%d  %s\n", __FILE__, __LINE__, #cond);                                     \
            std::exit(1);                                                                                              \
        }                                                                                                              \
    } while (0)

using namespace nextpilot::plotscope::storage;
using nextpilot::plotscope::instantiation::ServiceTypeTag;

namespace {

// 基准 storageMain.ts 的落点：<userDataDir>/User/globalStorage/state.vscdb 与
// <userDataDir>/User/workspaceStorage/<workspace.id>/state.vscdb；裸壳是空窗口，
// workspace.id 取基准 workspace.ts:156 的 'empty-window'。
QString globalDatabasePath(const QString &root)
{
    return QDir(root).filePath(QStringLiteral("User/globalStorage/state.vscdb"));
}

QString workspaceDatabasePath(const QString &root)
{
    return QDir(root).filePath(QStringLiteral("User/workspaceStorage/empty-window/state.vscdb"));
}

// 直接用 Qt SQL 读库校验 on-disk 形态（不经 StorageService，避免自证）。
struct RowCount
{
    int keys = 0;
    QString rawValue;
};

RowCount readRow(const QString &databasePath, const QString &key)
{
    RowCount result;
    const QString connectionName = QStringLiteral("ps.test.inspector");
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
        db.setDatabaseName(databasePath);
        if (db.open())
        {
            QSqlQuery query(db);
            query.prepare(QStringLiteral("SELECT value FROM ItemTable WHERE key = ?"));
            query.bindValue(0, key);
            if (query.exec())
            {
                while (query.next())
                {
                    ++result.keys;
                    result.rawValue = query.value(0).toString();
                }
            }
            db.close();
        }
        db = QSqlDatabase{};
    }
    QSqlDatabase::removeDatabase(connectionName);
    return result;
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    CHECK(ServiceTypeTag<IStorageService>::value() == QStringLiteral("storageService"));

    QTemporaryDir dir;
    CHECK(dir.isValid());
    CHECK(QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE")));

    // 1) 首次启动 isNew；写入 + flush 落 state.vscdb
    {
        StorageService storage(dir.path());
        CHECK(storage.isNew(Application));
        CHECK(storage.isNew(Workspace));
        storage.store(QStringLiteral("windowsState"),
                      QJsonObject{{QStringLiteral("windowGeometry"), QStringLiteral("abc")}}, Application);
        storage.store(QStringLiteral("layout.dockVersion"), 4, Workspace);
        storage.store(QStringLiteral("layout.adsLayout"), QStringLiteral("YWRz"), Workspace);
        CHECK(storage.getObject(QStringLiteral("windowsState"), Application)
                  .value(QStringLiteral("windowGeometry"))
                  .toString() == QStringLiteral("abc"));
        CHECK(storage.getNumber(QStringLiteral("layout.dockVersion"), Workspace, -1.0) == 4);
        storage.flush();
        CHECK(QFile::exists(globalDatabasePath(dir.path())));
        CHECK(QFile::exists(workspaceDatabasePath(dir.path())));
    }

    // 2) on-disk schema 与基准逐字一致：ItemTable(key TEXT UNIQUE ON CONFLICT REPLACE, value BLOB)
    {
        const QString connectionName = QStringLiteral("ps.test.schema");
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
        db.setDatabaseName(globalDatabasePath(dir.path()));
        CHECK(db.open());
        QSqlQuery query(db);
        CHECK(query.exec(QStringLiteral("SELECT sql FROM sqlite_master WHERE type='table' AND name='ItemTable'")));
        CHECK(query.next());
        const QString createSql = query.value(0).toString();
        CHECK(createSql.contains(QStringLiteral("key TEXT UNIQUE ON CONFLICT REPLACE")));
        CHECK(createSql.contains(QStringLiteral("value BLOB")));

        QSqlQuery columns(db);
        CHECK(columns.exec(QStringLiteral("PRAGMA table_info(ItemTable)")));
        int columnCount = 0;
        while (columns.next())
            ++columnCount;
        CHECK(columnCount == 2);

        // 键唯一 + ON CONFLICT REPLACE：同键写两次，表里只剩一行且值是最新的。
        QSqlQuery insert(db);
        insert.prepare(QStringLiteral("INSERT INTO ItemTable (key, value) VALUES (?, ?)"));
        insert.bindValue(0, QStringLiteral("ps.test.replace"));
        insert.bindValue(1, QStringLiteral("one"));
        CHECK(insert.exec());
        insert.bindValue(1, QStringLiteral("two"));
        CHECK(insert.exec());
        db.close();
        db = QSqlDatabase{};
        QSqlDatabase::removeDatabase(connectionName);
    }
    {
        const RowCount row = readRow(globalDatabasePath(dir.path()), QStringLiteral("ps.test.replace"));
        CHECK(row.keys == 1);
        CHECK(row.rawValue == QStringLiteral("two"));
    }

    // 3) 跨实例读回（落盘生效）；isNew 变 false；作用域互不串；类型按基准 JSON 解析还原
    {
        StorageService storage(dir.path());
        CHECK(!storage.isNew(Application));
        CHECK(!storage.isNew(Workspace));
        CHECK(storage.getObject(QStringLiteral("windowsState"), Application)
                  .value(QStringLiteral("windowGeometry"))
                  .toString() == QStringLiteral("abc"));
        CHECK(storage.getNumber(QStringLiteral("layout.dockVersion"), Workspace, -1.0) == 4);
        CHECK(storage.get(QStringLiteral("layout.adsLayout"), Workspace) == QStringLiteral("YWRz"));
        CHECK(storage.getObject(QStringLiteral("windowsState"), Workspace).isEmpty());
        // 基准 marker 语义：首次写 true，第二次启动翻成 false，此后保持 false。
        CHECK(storage.get(QStringLiteral("__$__isNewStorageMarker"), Application) == QStringLiteral("false"));

        // 4) remove 只改内存，flush 后表里消失
        storage.remove(QStringLiteral("windowsState"), Application);
        CHECK(storage.getObject(QStringLiteral("windowsState"), Application).isEmpty());
        storage.flush();
    }
    {
        StorageService storage(dir.path());
        CHECK(storage.getObject(QStringLiteral("windowsState"), Application).isEmpty());
        CHECK(storage.keys(Application).contains(QStringLiteral("ps.test.replace")));
    }

    // 5) PROFILE / APPLICATION_SHARED 骨架：单 profile 落同一全局库，getStorage 分支已接通
    {
        StorageService storage(dir.path());
        storage.store(QStringLiteral("workbench.sideBar.size"), 300, Profile);
        CHECK(storage.getNumber(QStringLiteral("workbench.sideBar.size"), ApplicationShared, -1.0) == 300);
        CHECK(storage.keys(Profile).contains(QStringLiteral("workbench.sideBar.size")));
        storage.store(QStringLiteral("workbench.sideBar.hidden"), true, ApplicationShared);
        CHECK(storage.getBoolean(QStringLiteral("workbench.sideBar.hidden"), Application, false));
        storage.flush();
    }

    // 6) 损坏库按空存储启动：不崩、不阻断，退化为内存态
    {
        QFile bad(workspaceDatabasePath(dir.path()));
        CHECK(bad.open(QIODevice::WriteOnly | QIODevice::Truncate));
        bad.write("not a sqlite database");
        bad.close();

        StorageService storage(dir.path());
        CHECK(storage.getNumber(QStringLiteral("layout.dockVersion"), Workspace, -1.0) == -1.0);
        CHECK(storage.isNew(Workspace));
        storage.store(QStringLiteral("k"), true, Workspace);
        CHECK(storage.getBoolean(QStringLiteral("k"), Workspace, false));
        storage.flush(); // 内存态，flush 不落盘也不崩
    }

    std::printf("[storage] ok\n");
    return 0;
}
