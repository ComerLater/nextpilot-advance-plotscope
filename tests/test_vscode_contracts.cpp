// VSCode 1:1 契约验收：Event/Emitter、IReference/ReferenceCollection、
// CancellationToken、URI/IExtUri/IUriIdentityService、ITextModel 接口形状、
// IProgressService、IFileService。纯契约测试，无业务依赖，工作台模式也建。
#define DOCTEST_CONFIG_IMPLEMENTATION_IN_DLL
#include "doctest/doctest.h"

#include "base/common/asyncReference.h"
#include "base/common/cancellation.h"
#include "base/common/event.h"
#include "base/common/lifecycle.h"
#include "base/common/resources.h"
#include "base/common/uri.h"
#include "editor/common/model.h"
#include "platform/editor/common/editor.h"
#include "platform/files/common/files.h"
#include "platform/progress/common/progress.h"
#include "platform/uriIdentity/common/uriIdentity.h"

#include <QHash>

#include <memory>
#include <string>
#include <unordered_map>

using namespace nextpilot::plotscope;

namespace {

struct Foo
{
    int v = 0;
};

struct CountingCollection final : base::ReferenceCollection<Foo>
{
    int created = 0;
    int destroyed = 0;
    std::shared_ptr<Foo> createReferencedObject(const std::string &) override
    {
        ++created;
        return std::make_shared<Foo>();
    }
    void destroyReferencedObject(const std::string &, Foo &) override { ++destroyed; }
};

struct DummyTextModel final : editor::ITextModel
{
    foundation::URI m_uri = foundation::URI::parse(QStringLiteral("dataset:/0/t/c"));
    int m_version = 0;
    foundation::Emitter<void> m_change;
    foundation::Emitter<void> m_willDispose;

    const foundation::URI &uri() const override { return m_uri; }
    int getVersionId() const override { return m_version; }
    QString getValue() const override { return QStringLiteral("0,1\n1,2"); }
    std::unique_ptr<editor::ITextSnapshot> createSnapshot() const override { return nullptr; }
    int getLineCount() const override { return 2; }
    QString getLineContent(int line) const override
    {
        return line == 1 ? QStringLiteral("0,1") : QStringLiteral("1,2");
    }
    bool isReadonly() const override { return true; }
    foundation::Event<void> onDidChangeContent() const override { return m_change.event(); }
    foundation::Event<void> onWillDispose() const override { return m_willDispose.event(); }
    void dispose() override { m_willDispose.fire(); }
};

} // namespace

TEST_CASE("contracts: Event subscribe/unsubscribe/dispose")
{
    foundation::Emitter<int> em;
    int seen = 0;
    auto sub = em.event()([&](const int &x) { seen += x; });
    em.fire(5);
    CHECK(seen == 5);
    sub->dispose();
    em.fire(99);
    CHECK(seen == 5); // 退订后不再收到

    auto sub2 = em.event()([&](const int &x) { seen += x; });
    em.dispose();
    em.fire(1);
    CHECK(seen == 5); // dispose 后无通知
    sub2->dispose();
}

TEST_CASE("contracts: ReferenceCollection 首份创建/末份销毁/幂等")
{
    CountingCollection c;
    auto r1 = c.acquire(QStringLiteral("k").toStdString());
    auto r2 = c.acquire(QStringLiteral("k").toStdString());
    CHECK(c.created == 1);
    r1->object().v = 7;
    CHECK(r2->object().v == 7); // 同一对象
    CHECK(c.destroyed == 0);
    r1->dispose();
    r1->dispose(); // 幂等
    CHECK(c.destroyed == 0);
    r2->dispose();
    CHECK(c.destroyed == 1); // 末份销毁
    auto r3 = c.acquire(QStringLiteral("k").toStdString());
    CHECK(c.created == 2); // 重建
    r3->dispose();
}

TEST_CASE("contracts: CancellationToken 取消一次/二次 no-op/parent 联动")
{
    foundation::CancellationTokenSource src;
    auto &token = src.token();
    CHECK_FALSE(token.isCancellationRequested());
    int fired = 0;
    auto sub = token.onCancellationRequested()([&]() { ++fired; });
    src.cancel();
    CHECK(token.isCancellationRequested());
    CHECK(fired == 1);
    src.cancel();
    CHECK(fired == 1); // 只触发一次
    sub->dispose();

    foundation::CancellationTokenSource parent;
    foundation::CancellationTokenSource child(&parent.token());
    int childFired = 0;
    child.token().onCancellationRequested()([&]() { ++childFired; });
    parent.cancel();
    CHECK(child.token().isCancellationRequested());
    CHECK(childFired == 1);
}

TEST_CASE("contracts: Cancelled token 后注册监听也立即收到一次")
{
    foundation::CancellationTokenSource src;
    src.cancel();
    int fired = 0;
    auto sub = src.token().onCancellationRequested()([&]() { ++fired; });
    CHECK(fired == 1);
    sub->dispose();
}

TEST_CASE("contracts: URI parse/toString/with")
{
    auto u = foundation::URI::parse(QStringLiteral("dataset:/0/t/c?x=1#f"));
    CHECK(u.scheme() == QStringLiteral("dataset"));
    CHECK(u.path() == QStringLiteral("/0/t/c"));
    CHECK(u.query() == QStringLiteral("x=1"));
    CHECK(u.fragment() == QStringLiteral("f"));
    CHECK(u.toString() == QStringLiteral("dataset:/0/t/c?x=1#f"));
    auto f = foundation::URI::file(QStringLiteral("/tmp/a.csv"));
    CHECK(f.scheme() == QStringLiteral("file"));
    CHECK(f.toString() == QStringLiteral("file:/tmp/a.csv"));
}

TEST_CASE("contracts: IUriIdentityService 规范化大小写与 .. 段")
{
    uriIdentity::UriIdentityService svc;
    auto u = foundation::URI::parse(QStringLiteral("dataset:/0/T/C/../c"));
    auto canon = svc.asCanonicalUri(u);
    CHECK(canon.path() == QStringLiteral("/0/t/c"));
    CHECK(svc.extUri().ignorePathCasing(u));
    auto a = foundation::URI::parse(QStringLiteral("dataset:/0/t/c"));
    auto b = foundation::URI::parse(QStringLiteral("dataset:/0/T/C"));
    CHECK(svc.extUri().isEqual(&a, &b));
    CHECK(svc.extUri().getComparisonKey(a).isEmpty() == false);
}

TEST_CASE("contracts: ITextModel 接口形状与逻辑行")
{
    DummyTextModel model;
    CHECK(model.getLineCount() == 2);
    CHECK(model.getLineContent(1) == QStringLiteral("0,1"));
    CHECK(model.getLineContent(2) == QStringLiteral("1,2"));
    CHECK(model.isReadonly());
    CHECK(model.uri().scheme() == QStringLiteral("dataset"));
    CHECK(model.createSnapshot() == nullptr); // 接口允许 null（未实现的 schema）
}

TEST_CASE("contracts: IProgressService withProgress 同步报告")
{
    progress::IProgressService svc;
    progress::IProgressOptions opts;
    opts.title = "load";
    opts.total = 10;
    int result = svc.withProgress<int>(opts, [](progress::IProgress<> &p) {
        p.report({3, 10});
        return 42;
    });
    CHECK(result == 42);
}

TEST_CASE("contracts: IFileService 按 scheme 解析 provider")
{
    struct DummyProvider final : files::IFileSystemProvider
    {
        bool stat(const foundation::URI &, files::IStat &out) const override
        {
            out.type = files::FileType::File;
            out.size = 3;
            return true;
        }
    } provider;

    // IFileService 是纯接口：用一个最小实现验证 provider 注册/解析语义。
    struct Service final : files::IFileService
    {
        QHash<QString, files::IFileSystemProvider *> providers;
        std::unique_ptr<base::IDisposable> registerProvider(const QString &s, files::IFileSystemProvider *p) override
        {
            providers.insert(s, p);
            return base::toDisposable([this, s] { providers.remove(s); });
        }
        files::IFileSystemProvider *getProvider(const QString &s) const override { return providers.value(s, nullptr); }
        bool canHandleResource(const foundation::URI &u) const override { return providers.contains(u.scheme()); }
        bool resolve(const foundation::URI &u, files::IStat &out) const override
        {
            auto *p = getProvider(u.scheme());
            return p && p->stat(u, out);
        }
        bool readFile(const foundation::URI &, QByteArray &out) const override
        {
            out = "abc";
            return true;
        }
    } svc;

    auto reg = svc.registerProvider(QStringLiteral("dataset"), &provider);
    auto u = foundation::URI::parse(QStringLiteral("dataset:/0/t/c"));
    CHECK(svc.canHandleResource(u));
    files::IStat st;
    CHECK(svc.resolve(u, st));
    CHECK(st.type == files::FileType::File);
    CHECK(st.size == 3);
    reg->dispose();
    CHECK_FALSE(svc.canHandleResource(u));
}

namespace {

struct AsyncCollection final : base::AsyncReferenceCollection<Foo>
{
    int destroyed = 0;
    std::unordered_map<std::string, std::weak_ptr<base::Deferred<Foo>>> m_slots;

    std::shared_ptr<base::Deferred<Foo>> createReferencedObject(const std::string &key) override
    {
        auto deferred = std::make_shared<base::Deferred<Foo>>();
        m_slots[key] = deferred;
        return deferred;
    }
    void destroyReferencedObject(const std::string &, base::Deferred<Foo> &) override { ++destroyed; }

    void resolveKey(const std::string &key, int value)
    {
        auto found = m_slots.find(key);
        if (found == m_slots.end())
            return;
        if (auto slot = found->second.lock())
            slot->resolve(std::make_shared<Foo>(Foo{value}));
    }
    void rejectKey(const std::string &key)
    {
        auto found = m_slots.find(key);
        if (found == m_slots.end())
            return;
        if (auto slot = found->second.lock())
            slot->reject(QStringLiteral("boom"));
    }
};

} // namespace

TEST_CASE("contracts: 借条 Promise 两条终态路径（resolve/reject/dispose）")
{
    AsyncCollection collection;
    auto ticket = collection.acquire("channel");
    CHECK(ticket->object() == nullptr); // 未解析：借条立刻可用，对象还没有

    int resolved = 0;
    int rejected = 0;
    auto resolveSub = ticket->onDidResolve()([&](const base::AsyncResolvedEvent<Foo> &event) {
        ++resolved;
        if (event.object)
            CHECK(event.object->v == 42);
    });
    auto rejectSub = ticket->onDidReject()([&](const QString &) { ++rejected; });

    collection.resolveKey("channel", 42);
    CHECK(resolved == 1);
    CHECK(rejected == 0);
    REQUIRE(ticket->object() != nullptr);
    CHECK(ticket->object()->v == 42);

    // 晚订阅重放：对位已 settled 的 Promise 上 .then() 立即回调。
    int late = 0;
    auto lateSub = ticket->onDidResolve()([&](const base::AsyncResolvedEvent<Foo> &) { ++late; });
    CHECK(late == 1);

    // 同 key 共享：第二张借条立即拿到同一对象；dispose 第一张不销毁。
    auto other = collection.acquire("channel");
    CHECK(other->object() == ticket->object());
    ticket->dispose();
    CHECK(collection.destroyed == 0);
    CHECK(other->object() != nullptr);

    // 未解析时 dispose = 取消等待（发 reject），并归还引用。
    auto pending = collection.acquire("pending");
    QString reason;
    auto cancelSub = pending->onDidReject()([&](const QString &r) { reason = r; });
    pending->dispose();
    CHECK(reason == QStringLiteral("cancelled"));
    CHECK(pending->object() == nullptr);
    CHECK(collection.destroyed == 1);

    // 失败路径：reject 只发一次，借条自动归还引用。
    auto failing = collection.acquire("failing");
    int failCount = 0;
    auto failSub = failing->onDidReject()([&](const QString &r) {
        ++failCount;
        CHECK(r == QStringLiteral("boom"));
    });
    collection.rejectKey("failing");
    CHECK(failCount == 1);
    CHECK(failing->object() == nullptr);
    CHECK(collection.destroyed == 2);

    other->dispose();
    CHECK(collection.destroyed == 3);
    resolveSub->dispose();
    rejectSub->dispose();
    lateSub->dispose();
    cancelSub->dispose();
    failSub->dispose();
}
