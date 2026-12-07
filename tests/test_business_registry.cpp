#include "doctest/doctest.h"

#include "RegistryNode.h"
// 字节出入口登记表：机制验收用真表，不用替身表（表的 API 本身就是被测面）。
#include "Inlet.h"
#include "Outlet.h"
#include "InletRegistry.h"
#include "OutletRegistry.h"

#include <QString>
#include <QStringList>

#include <memory>
#include <utility>

/*
 * registry 注册面验收（ps_business_registry 的 StaticTable / OrderedTable）：
 *   - 先到者为准 + valid() 闸门（既有行为不回归）
 *   - 凭据撤销：registerEntry 返回 IDisposable，dispose 只摘自己那一条
 *   - provider 归属：keysOfProvider 保序，removeByProvider 整批撤
 *   - 通知：onDidRegister 拿到新 id，dispose 后不再收
 *   - 冻结：freeze 后写操作全拒收，查询不受影响
 */
using namespace nextpilot::plotscope;
using workbench::OrderedTable;
using workbench::StaticTable;

namespace {

struct Entry
{
    QString id;
    QString displayName;
    bool valid() const { return !id.isEmpty(); }
};

// 测试专用表：与真实机制表（RecordingBackendRegistry 等）同构。
class TestTable : public StaticTable<Entry>
{
public:
    static bool add(const QString &id, const QString &provider = {}) { return insert(id, Entry{id, id}, provider); }
};

} // namespace

TEST_CASE("registry: 凭据撤销只摘自己那一条")
{
    TestTable::reset();
    auto handle = TestTable::registerEntry(QStringLiteral("ulg"), Entry{QStringLiteral("ulg"), QStringLiteral("ULog")},
                                           QStringLiteral("builtin"));
    REQUIRE(handle != nullptr);
    CHECK(TestTable::count() == 1);
    CHECK(TestTable::find(QStringLiteral("ulg"))->displayName == QStringLiteral("ULog"));

    handle->dispose();
    CHECK(TestTable::count() == 0);
    handle->dispose(); // 幂等
    CHECK(TestTable::count() == 0);
}

TEST_CASE("registry: 重复 id 拿不到凭据，先到者不被覆盖")
{
    TestTable::reset();
    auto first = TestTable::registerEntry(QStringLiteral("blf"), Entry{QStringLiteral("blf"), QStringLiteral("BLF")});
    auto duplicate =
        TestTable::registerEntry(QStringLiteral("blf"), Entry{QStringLiteral("blf"), QStringLiteral("BLF2")});
    CHECK(first != nullptr);
    CHECK(duplicate == nullptr);
    CHECK(TestTable::find(QStringLiteral("blf"))->displayName == QStringLiteral("BLF"));
    first->dispose();
    CHECK(TestTable::count() == 0);
}

TEST_CASE("registry: 凭据对不上时不误删别人的条目")
{
    OrderedTable<Entry> table;
    quint64 firstToken = 0;
    quint64 secondToken = 0;
    REQUIRE(table.insert(QStringLiteral("a"), Entry{QStringLiteral("a"), {}}, &firstToken, QStringLiteral("pkgA")));
    REQUIRE(table.remove(QStringLiteral("a")));
    REQUIRE(table.insert(QStringLiteral("a"), Entry{QStringLiteral("a"), {}}, &secondToken, QStringLiteral("pkgB")));
    CHECK(firstToken != secondToken);
    CHECK(!table.remove(QStringLiteral("a"), firstToken)); // 老凭据失效
    CHECK(table.contains(QStringLiteral("a")));
    CHECK(table.remove(QStringLiteral("a"), secondToken));
    CHECK(!table.contains(QStringLiteral("a")));
}

TEST_CASE("registry: provider 归属保序，整批撤销按归属")
{
    TestTable::reset();
    TestTable::add(QStringLiteral("file"), QStringLiteral("pkgA"));
    TestTable::add(QStringLiteral("udp"), QStringLiteral("pkgA"));
    TestTable::add(QStringLiteral("mc"), QStringLiteral("pkgB"));

    CHECK(TestTable::keysOfProvider(QStringLiteral("pkgA")) ==
          QStringList({QStringLiteral("file"), QStringLiteral("udp")}));
    CHECK(TestTable::removeByProvider(QStringLiteral("pkgA")) == 2);
    CHECK(TestTable::count() == 1);
    CHECK(TestTable::find(QStringLiteral("mc")) != nullptr);
    CHECK(TestTable::removeByProvider(QStringLiteral("pkgA")) == 0);
    CHECK(TestTable::removeByProvider(QString()) == 0); // 空 provider 不整表清空
    CHECK(TestTable::count() == 1);
}

TEST_CASE("registry: onDidRegister 通知新条目，dispose 后不再收")
{
    TestTable::reset();
    QStringList seen;
    auto listener = TestTable::onDidRegister([&seen](const QString &id) { seen.append(id); });
    TestTable::add(QStringLiteral("mdf"));
    TestTable::add(QStringLiteral("mdf")); // 重复被拒，不通知
    listener->dispose();
    TestTable::add(QStringLiteral("rosbag2"));
    CHECK(seen == QStringList({QStringLiteral("mdf")}));
}

TEST_CASE("registry: 冻结后写操作全拒收，查询不受影响")
{
    TestTable::reset();
    TestTable::add(QStringLiteral("csv"));
    TestTable::freeze();
    CHECK(TestTable::isFrozen());
    CHECK(!TestTable::add(QStringLiteral("ulg")));
    CHECK(TestTable::registerEntry(QStringLiteral("ulg"), Entry{QStringLiteral("ulg"), {}}) == nullptr);
    CHECK(!TestTable::remove(QStringLiteral("csv")));
    CHECK(TestTable::removeByProvider(QStringLiteral("builtin")) == 0);
    CHECK(TestTable::find(QStringLiteral("csv")) != nullptr);
    CHECK(TestTable::count() == 1);
}

// === 字节出入口登记表（InletRegistry / OutletRegistry）===
// 机制验收：按 scheme 找 opener、找不到给明确错误、先到者为准、出口按 id 可查。
namespace {

class FakeInlet final : public byteio::IInlet
{
public:
    explicit FakeInlet(QString origin) : m_origin(std::move(origin)) {}

    qint64 read(char *, qint64) override { return 0; }
    bool atEnd() const override { return true; }
    qint64 totalBytes() const override { return 0; }
    QString origin() const override { return m_origin; }

private:
    QString m_origin;
};

class FakeOutlet final : public byteio::IOutlet
{
public:
    qint64 write(const char *, qint64 size) override { return size; }
    bool flush() override { return true; }
    void close() override {}
    QString target() const override { return QStringLiteral("fake"); }
};

} // namespace

TEST_CASE("registry: inlet 按 scheme 找到 opener，未知 scheme 明确报错")
{
    using namespace nextpilot::plotscope::byteio;
    InletTable::reset();
    REQUIRE(InletTable::insert(
        QStringLiteral("fake"),
        InletDescriptor{QStringLiteral("fake"), {QStringLiteral("fake")}, {}, [](const QString &origin, QString *) {
                            return std::make_shared<FakeInlet>(origin);
                        }}));

    QString err;
    const auto inlet = openInlet(QStringLiteral("fake://demo"), &err);
    REQUIRE(inlet.get() != nullptr);
    CHECK(inlet->origin() == QStringLiteral("fake://demo"));
    CHECK(err.isEmpty());

    CHECK(openInlet(QStringLiteral("nosuch://x"), &err).get() == nullptr);
    CHECK(!err.isEmpty());
    // 没有 scheme 的来源拒收，不猜
    CHECK(openInlet(QStringLiteral("plain-path.ulg"), &err).get() == nullptr);
    CHECK(!err.isEmpty());
}

TEST_CASE("registry: inlet 按扩展名反查类型 id，先到者为准")
{
    using namespace nextpilot::plotscope::byteio;
    InletTable::reset();
    REQUIRE(InletTable::insert(
        QStringLiteral("fakefile"),
        InletDescriptor{QStringLiteral("fakefile"),
                        {QStringLiteral("fakefile")},
                        {QStringLiteral("ulg")},
                        [](const QString &origin, QString *) { return std::make_shared<FakeInlet>(origin); }}));
    CHECK(inletIdForExtension(QStringLiteral("ulg")) == QStringLiteral("fakefile"));
    CHECK(inletIdForExtension(QStringLiteral(".ULG")) == QStringLiteral("fakefile"));
    CHECK(inletIdForExtension(QStringLiteral("csv")).isEmpty());
}

TEST_CASE("registry: outlet 按 scheme 找到 opener，append 透传")
{
    using namespace nextpilot::plotscope::byteio;
    OutletTable::reset();
    bool seenAppend = false;
    REQUIRE(OutletTable::insert(QStringLiteral("fakeout"),
                                OutletDescriptor{QStringLiteral("fakeout"),
                                                 {QStringLiteral("fakeout")},
                                                 [&seenAppend](const QString &, bool append, QString *) {
                                                     seenAppend = append;
                                                     return std::shared_ptr<IOutlet>(new FakeOutlet());
                                                 }}));

    CHECK(outletRegistered(QStringLiteral("fakeout")));
    QString err;
    CHECK(openOutlet(QStringLiteral("fakeout://sink"), true, &err).get() != nullptr);
    CHECK(seenAppend);
    CHECK(openOutlet(QStringLiteral("fakeout://sink"), false, &err).get() != nullptr);
    CHECK(!seenAppend);
    CHECK(openOutlet(QStringLiteral("nosuch://sink"), true, &err).get() == nullptr);
    CHECK(!err.isEmpty());
}
