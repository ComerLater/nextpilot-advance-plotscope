// IWorkingCopyBackupService / IWorkingCopyService 备份恢复验收（doctest，对位 VSCode 1.148.0）。
// 覆盖：
//   1. backup → hasBackupSync → resolve 内容/元数据往返（对位 workingCopyBackup.ts:47/64/70）；
//   2. getBackups 从 preamble 解析 identifier（对位 workingCopyBackupService.ts:411-480）；
//   3. discardBackup / discardBackups(except)（对位 :345/371）；
//   4. 崩溃写入中断（无 '\n' 结束符）视为损坏，resolve 返回 false（对位 :482）；
//   5. WorkingCopyService 注册去重/脏态跟踪/IDisposable 撤销（对位 workingCopyService.ts:183-350）。
// C++ 承载：Promise → 同步返回；VSBuffer → QByteArray；URI → QString。

#include "doctest/doctest.h"

#include "workbench/services/workingCopy/common/workingCopyBackupService.h"
#include "workbench/services/workingCopy/common/workingCopyService.h"
#include "workbench/services/workingCopy/common/workingCopyBackupTracker.h"
#include "workbench/services/editor/common/editorService.h"

#include <QTemporaryDir>
#include <QDir>
#include <QFile>
#include <QElapsedTimer>
#include <QCoreApplication>
#include <optional>

namespace {

using namespace nextpilot::plotscope::workbench;

// 测试用 working copy：最小 IWorkingCopy 实现。
class FakeWorkingCopy final : public IWorkingCopy
{
public:
    FakeWorkingCopy(QString typeId, QString resource, QString name, QByteArray content, bool dirty)
        : m_id{typeId, resource}, m_name(std::move(name)), m_content(std::move(content)), m_dirty(dirty)
    {
    }
    IWorkingCopyIdentifier identifier() const override { return m_id; }
    QString name() const override { return m_name; }
    bool isDirty() const override { return m_dirty; }
    QByteArray backupContent() const override { return m_content; }
    bool applyBackupContent(const QByteArray &content) override
    {
        if (m_content == content)
            return false;
        m_content = content;
        m_dirty = true;
        return true;
    }

    void setDirty(bool dirty) { m_dirty = dirty; }

private:
    IWorkingCopyIdentifier m_id;
    QString m_name;
    QByteArray m_content;
    bool m_dirty;
};

} // namespace

TEST_CASE("backup: backup/resolve 往返保留内容与 typeId 元数据")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    auto &svc = WorkingCopyBackupService::instance();
    svc.setBackupHomeProvider([&dir]() { return dir.path(); });
    svc.discardBackups();

    const IWorkingCopyIdentifier id{"workbench.editor.text", QStringLiteral("/tmp/a.lua")};
    CHECK(!svc.hasBackupSync(id));
    const QByteArray content = "local a = 1\nreturn a\n";
    REQUIRE(svc.backup(id, content));
    CHECK(svc.hasBackupSync(id));

    IResolvedWorkingCopyBackup resolved;
    REQUIRE(svc.resolve(id, resolved));
    CHECK(resolved.value == content);
    CHECK(QString::fromUtf8(resolved.meta).contains(QStringLiteral("workbench.editor.text")));
}

TEST_CASE("backup: getBackups 从 preamble 解析 identifier")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    auto &svc = WorkingCopyBackupService::instance();
    svc.setBackupHomeProvider([&dir]() { return dir.path(); });
    svc.discardBackups();

    const IWorkingCopyIdentifier a{"type.a", QStringLiteral("file:///tmp/x.cpp")};
    const IWorkingCopyIdentifier b{"type.b", QStringLiteral("untitled:Untitled-1")};
    REQUIRE(svc.backup(a, "x"));
    REQUIRE(svc.backup(b, "y"));

    const auto backups = svc.getBackups();
    CHECK(backups.size() == 2);
    bool sawA = false, sawB = false;
    for (const auto &id : backups)
    {
        if (id == a)
            sawA = true;
        if (id == b)
            sawB = true;
    }
    CHECK(sawA);
    CHECK(sawB);
}

TEST_CASE("backup: 含空格路径 preamble 不误切（对位基准 URI.toString 转义空格）")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    auto &svc = WorkingCopyBackupService::instance();
    svc.setBackupHomeProvider([&dir]() { return dir.path(); });
    svc.discardBackups();

    // 裸路径含空格：定长空格分隔符会被误切，须按 URI 转义约定编码 %20。
    const IWorkingCopyIdentifier id{"workbench.editor.text", QStringLiteral("/tmp/my project/脚本 一.lua")};
    REQUIRE(svc.backup(id, "space path content"));

    const auto backups = svc.getBackups();
    REQUIRE(backups.size() == 1);
    CHECK(backups.first().resource == id.resource);
    CHECK(backups.first().typeId == id.typeId);

    IResolvedWorkingCopyBackup resolved;
    REQUIRE(svc.resolve(id, resolved));
    CHECK(resolved.value == "space path content");
}

TEST_CASE("backup: discardBackup 与 discardBackups(except)")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    auto &svc = WorkingCopyBackupService::instance();
    svc.setBackupHomeProvider([&dir]() { return dir.path(); });
    svc.discardBackups();

    const IWorkingCopyIdentifier a{"t", QStringLiteral("/tmp/a")};
    const IWorkingCopyIdentifier b{"t", QStringLiteral("/tmp/b")};
    REQUIRE(svc.backup(a, "a"));
    REQUIRE(svc.backup(b, "b"));

    CHECK(svc.discardBackup(a));
    CHECK(!svc.hasBackupSync(a));
    CHECK(svc.hasBackupSync(b));

    // except 保留 b，清掉其它（此处已无其它）
    REQUIRE(svc.backup(a, "a2"));
    CHECK(svc.discardBackups({b}));
    CHECK(!svc.hasBackupSync(a));
    CHECK(svc.hasBackupSync(b));
}

TEST_CASE("backup: 损坏备份（无结束符）resolve 返回 false")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    auto &svc = WorkingCopyBackupService::instance();
    svc.setBackupHomeProvider([&dir]() { return dir.path(); });
    svc.discardBackups();

    const IWorkingCopyIdentifier id{"t", QStringLiteral("/tmp/corrupt")};
    REQUIRE(svc.backup(id, "payload"));
    // 覆写为无 '\n' 的损坏内容（模拟崩溃写入中断）。
    // 不依赖私有 backupFilePath：从备份根目录下 file scheme 子目录取唯一文件。
    QDir schemeDir(QDir(svc.backupWorkspaceHome()).filePath(QStringLiteral("file")));
    const QStringList files = schemeDir.entryList(QDir::Files);
    REQUIRE(files.size() == 1);
    const QString realPath = schemeDir.filePath(files.first());
    QFile f(realPath);
    REQUIRE(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write("no-preamble-end-marker");
    f.close();

    IResolvedWorkingCopyBackup resolved;
    CHECK(!svc.resolve(id, resolved));
}

TEST_CASE("workingCopy: 注册去重 / 脏态跟踪 / 撤销登记")
{
    auto &svc = WorkingCopyService::instance();
    // 清理可能残留：撤销全部现有登记。
    for (IWorkingCopy *wc : svc.workingCopies())
    {
        // 通过重新注册去重无法直接清；本测试用唯一 resource 避免与它人冲突。
        (void)wc;
    }

    FakeWorkingCopy a("type.a", QStringLiteral("wc://a"), "A", "ca", true);
    FakeWorkingCopy b("type.b", QStringLiteral("wc://b"), "B", "cb", false);

    auto regA = svc.registerWorkingCopy(&a);
    REQUIRE(regA != nullptr);
    // 同 resource+typeId 重复登记拒绝（对位基准抛错，C++ 返回 nullptr）。
    FakeWorkingCopy dup("type.a", QStringLiteral("wc://a"), "dup", "x", false);
    CHECK(svc.registerWorkingCopy(&dup) == nullptr);
    auto regB = svc.registerWorkingCopy(&b);
    REQUIRE(regB != nullptr);

    CHECK(svc.workingCopies().size() >= 2);
    CHECK(svc.has(a.identifier()));
    CHECK(svc.has(QStringLiteral("wc://a")));
    CHECK(svc.get(a.identifier()) == &a);
    CHECK(svc.isDirty(QStringLiteral("wc://a")));
    CHECK(!svc.isDirty(QStringLiteral("wc://b")));
    CHECK(svc.dirtyCount() >= 1);
    CHECK(svc.hasDirty());

    // 内容/脏态变化转发（对位基准 onDidChangeContent/onDidChangeDirty）。
    int contentChanges = 0;
    QObject::connect(&svc, &WorkingCopyService::didChangeContent,
                     [&contentChanges](IWorkingCopy *) { ++contentChanges; });
    a.setDirty(false);
    svc.notifyChanged(&a);
    CHECK(contentChanges == 1);

    // 撤销登记（对位基准 IDisposable.dispose → onDidUnregister）。
    regA->dispose();
    CHECK(!svc.has(a.identifier()));

    // b 的登记也撤销，避免跨测试残留。
    regB->dispose();
    CHECK(!svc.has(b.identifier()));
}

TEST_CASE("tracker: 脏态驱动备份 / 保存后丢弃 / joinBackups 冲刷")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    auto &backup = WorkingCopyBackupService::instance();
    backup.setBackupHomeProvider([&dir]() { return dir.path(); });
    backup.discardBackups();

    auto &wcs = WorkingCopyService::instance();
    auto &tracker = WorkingCopyBackupTracker::instance();
    tracker.setWorkingCopyService(&wcs);
    tracker.setBackupDelay(0);

    FakeWorkingCopy wc("workbench.editor.text", QStringLiteral("tracker://dirty.lua"), "dirty", "unsaved content",
                       true);
    auto reg = wcs.registerWorkingCopy(&wc);
    REQUIRE(reg != nullptr);

    // 脏态变化 → tracker.scheduleBackup；joinBackups 冲刷落盘（对位 shutdown joinBackups）。
    wcs.notifyChanged(&wc);
    tracker.joinBackups();
    CHECK(backup.hasBackupSync(wc.identifier()));
    IResolvedWorkingCopyBackup resolved;
    REQUIRE(backup.resolve(wc.identifier(), resolved));
    CHECK(resolved.value == "unsaved content");

    // 保存变干净 → tracker.onDidChangeDirty → discardBackup（对位基准保存后删备份）。
    wc.setDirty(false);
    wcs.notifyChanged(&wc);
    CHECK(!backup.hasBackupSync(wc.identifier()));

    reg->dispose();
    tracker.setBackupDelay(1000);
}

TEST_CASE("tracker: applyBackupContent 回填内容并标脏")
{
    FakeWorkingCopy wc("type", QStringLiteral("restore://x"), "x", "disk", false);
    REQUIRE(wc.applyBackupContent(QByteArray("recovered from backup")));
    CHECK(wc.isDirty());
    // 相同内容重复回填视为无变化（对位基准已恢复则不重复 resolve）。
    wc.setDirty(false);
    CHECK(!wc.applyBackupContent(QByteArray("recovered from backup")));
}

TEST_CASE("workingCopy: onDidSave 契约原因/来源透传 + 未登记不 fire")
{
    auto &svc = WorkingCopyService::instance();
    FakeWorkingCopy wc("save.type", QStringLiteral("save://e"), "save", "body", false);

    int saveCount = 0;
    std::optional<SaveReason> lastReason;
    std::optional<SaveSource> lastSource;
    IWorkingCopy *lastWc = nullptr;
    QObject::connect(&svc, &WorkingCopyService::didSave, [&](IWorkingCopy *w, const IWorkingCopySaveEvent &e) {
        ++saveCount;
        lastWc = w;
        lastReason = e.reason;
        lastSource = e.source;
    });

    // 未登记副本保存不转发（对位基准只转发已登记 workingCopy）。
    IWorkingCopySaveEvent ev;
    ev.reason = SaveReason::Explicit;
    svc.notifySaved(&wc, ev);
    CHECK(saveCount == 0);

    auto reg = svc.registerWorkingCopy(&wc);
    REQUIRE(reg != nullptr);
    IWorkingCopySaveEvent autoEv;
    autoEv.reason = SaveReason::Auto;
    autoEv.source = QStringLiteral("autoSave");
    svc.notifySaved(&wc, autoEv);
    CHECK(saveCount == 1);
    CHECK(lastWc == &wc);
    REQUIRE(lastReason.has_value());
    CHECK(*lastReason == SaveReason::Auto);
    REQUIRE(lastSource.has_value());
    CHECK(*lastSource == QStringLiteral("autoSave"));

    // SaveReason 枚举值逐字对位基准 1-4。
    CHECK(static_cast<int>(SaveReason::Explicit) == 1);
    CHECK(static_cast<int>(SaveReason::Auto) == 2);
    CHECK(static_cast<int>(SaveReason::FocusChange) == 3);
    CHECK(static_cast<int>(SaveReason::WindowChange) == 4);

    reg->dispose();
}

TEST_CASE("tracker: 防抖窗口内 onDidSave 撤销 pending，避免旧内容写回备份")
{
    // 本 exe 用共享 doctest main（无 QCoreApplication），QTimer 需一个应用实例才能驱动定时器；
    // 用进程级静态实例构造一次（原测试正是缺少它才恒真）。
    static int argc = 1;
    static char arg0[] = "wc_backup_test";
    static char *argv[] = {arg0};
    [[maybe_unused]] static QCoreApplication app(argc, argv);

    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    auto &backup = WorkingCopyBackupService::instance();
    backup.setBackupHomeProvider([&dir]() { return dir.path(); });
    backup.discardBackups();

    auto &wcs = WorkingCopyService::instance();
    auto &tracker = WorkingCopyBackupTracker::instance();
    tracker.setWorkingCopyService(&wcs);
    tracker.setBackupDelay(80); // 短防抖：等待 > 80ms 后未撤销的 pending 必定落盘

    const auto waitForBackupTimer = []() {
        QElapsedTimer timer;
        timer.start();
        while (timer.elapsed() < 200)
            QCoreApplication::processEvents();
    };

    // 对照组：脏 → 调度 pending，不保存 → 定时器到点应落盘（证明等待时间足够，测试非恒真）。
    FakeWorkingCopy unsaved("save.race.a", QStringLiteral("save://race_a.lua"), "raceA", "dirty text", true);
    auto regA = wcs.registerWorkingCopy(&unsaved);
    REQUIRE(regA != nullptr);
    wcs.notifyChanged(&unsaved);
    waitForBackupTimer();
    CHECK(backup.hasBackupSync(unsaved.identifier())); // 对照组必须为真

    // 实验组：脏 → 调度 pending → 防抖窗口内保存（onDidSave 撤销 pending + discardBackup）
    // → 定时器到点不应把旧内容写回备份。
    backup.discardBackups();
    FakeWorkingCopy saved("save.race.b", QStringLiteral("save://race_b.lua"), "raceB", "dirty text", true);
    auto regB = wcs.registerWorkingCopy(&saved);
    REQUIRE(regB != nullptr);
    wcs.notifyChanged(&saved);
    IWorkingCopySaveEvent ev;
    ev.reason = SaveReason::Explicit;
    saved.setDirty(false); // 真实保存链路先落盘、清脏，再发 didSave
    wcs.notifySaved(&saved, ev);
    waitForBackupTimer();
    CHECK(!backup.hasBackupSync(saved.identifier())); // 实验组必须为假

    regA->dispose();
    regB->dispose();
    tracker.setBackupDelay(1000);
}

namespace {
// 恢复链路测试用编辑器服务：openEditor 返回哨兵，workingCopyFor 按 resource 返回预置 wc，
// 模拟"重启后重开编辑器并拿到工作副本"（对位基准 handler.isOpen/createEditor）。
class RestoreEditorService final : public IEditorService
{
public:
    QList<IWebviewEditor> customEditors() const override { return {}; }
    QString editorViewTypeFor(const IResourceEditorInput &) const override
    {
        return QStringLiteral("workbench.editor.text");
    }
    CustomTextEditorProvider *providerFor(const QString &) const override { return nullptr; }
    QWidget *openEditor(const QString &, const IResourceEditorInput &) override
    {
        return reinterpret_cast<QWidget *>(0x1);
    }
    bool save(const EditorInputPtr &) override { return true; }
    EditorInputPtr saveAs(const EditorInputPtr &, const IResourceEditorInput &) override { return nullptr; }
    IWorkingCopy *workingCopyFor(const IResourceEditorInput &ref) const override
    {
        for (IWorkingCopy *wc : m_copies)
            if (wc->identifier().resource == ref.resource)
                return wc;
        return nullptr;
    }
    QVector<IWorkingCopy *> m_copies;
};
} // namespace

TEST_CASE("tracker: restoreBackups 端到端恢复（枚举→重开→resolve 回填→标脏）")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    auto &backup = WorkingCopyBackupService::instance();
    backup.setBackupHomeProvider([&dir]() { return dir.path(); });
    backup.discardBackups();

    // 1) 真实写入一份"崩溃前未保存"备份。
    const IWorkingCopyIdentifier id{"workbench.editor.text", QStringLiteral("restore://crash.lua")};
    const QByteArray unsaved = "local x = 42 -- 未保存\n";
    REQUIRE(backup.backup(id, unsaved));
    CHECK(backup.hasBackupSync(id));

    // 2) 重启后的工作副本：磁盘内容旧、未脏（模拟刚打开）。
    FakeWorkingCopy wc("workbench.editor.text", QStringLiteral("restore://crash.lua"), "crash", "old disk content",
                       false);
    RestoreEditorService editor;
    editor.m_copies.append(&wc);

    auto &tracker = WorkingCopyBackupTracker::instance();
    tracker.setEditorService(&editor);

    // 3) restoreBackups：枚举备份 → workingCopyFor 命中 → resolve → applyBackupContent 回填标脏。
    const int restored = tracker.restoreBackups();
    CHECK(restored == 1);
    CHECK(wc.isDirty());
    CHECK(wc.backupContent() == unsaved);

    // 4) 内容已恢复后不再重复 resolve（对位基准 contentVersion 去重语义）。
    tracker.setEditorService(nullptr);
}
