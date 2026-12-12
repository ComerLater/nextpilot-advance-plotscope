// Statusbar 生产方契约验收（A + C）：把 VSCode editorStatus / notificationsStatus /
// accessibilityStatus 三套状态栏项搬进 minimal 后的契约一致性测试。
// 断言：条目 id/name/text/command/alignment/priority 逐字对齐基准 1.148.0；
// ITextModel 编码/EOL/缩进契约；AccessibilityService support 切换与事件。

#include "editor/common/model.h"
#include "platform/accessibility/common/accessibility.h"
#include "platform/accessibility/browser/accessibilityService.h"
#include "workbench/browser/parts/statusbar/statusbarPart.h"
#include "workbench/browser/parts/editor/editorStatus.h"
#include "workbench/browser/parts/notifications/notificationsStatus.h"
#include "workbench/contrib/accessibility/browser/accessibilityStatus.h"
#include "workbench/services/editor/common/codeEditor.h"
#include "platform/instantiation/common/instantiation.h"

#include <QJsonValue>

#include "doctest_compat.h"

namespace {

using namespace nextpilot::plotscope;
using nextpilot::plotscope::instantiation::ServiceCollection;
using nextpilot::plotscope::instantiation::ServiceIdentifier;
using nextpilot::plotscope::instantiation::ServicesAccessor;

// 最小 ServicesAccessor：按 ServiceIdentifier.name() 查注入的实例。
ServicesAccessor makeAccessor(const QHash<QString, void *> &instances)
{
    return ServicesAccessor(
        [instances](const QString &name, const QString &) -> void * { return instances.value(name, nullptr); });
}

} // namespace

TEST_CASE("statusbar-contrib: ITextModel 编码/EOL/缩进契约默认值")
{
    // 对位基准 ITextModel.getEncoding()/getEOL()/getOptions()：本仓默认 UTF-8/LF/4 空格，
    // 所有不带元数据的实现（SyntheticTextModel/ChannelTextModel）走这组兜底。
    struct PlainModel final : editor::ITextModel
    {
        foundation::URI m_uri;
        const foundation::URI &uri() const override { return m_uri; }
        int getVersionId() const override { return 1; }
        QString getValue() const override { return QStringLiteral("a\nb"); }
        std::unique_ptr<editor::ITextSnapshot> createSnapshot() const override { return nullptr; }
        int getLineCount() const override { return 2; }
        QString getLineContent(int) const override { return QString(); }
        bool isReadonly() const override { return false; }
        foundation::Event<void> onDidChangeContent() const override { return foundation::eventNoneVoid(); }
        foundation::Event<void> onWillDispose() const override { return foundation::eventNoneVoid(); }
        void dispose() override {}
    } model;

    CHECK(model.getEncoding() == QStringLiteral("UTF-8"));
    CHECK(model.getEOL() == QStringLiteral("\n"));
    CHECK(model.tabSize() == 4);
    CHECK(model.insertSpaces());
    CHECK(model.getLanguageId().isEmpty());
}

TEST_CASE("statusbar-contrib: editorStatus 六项契约逐字对齐 VSCode 1.148.0")
{
    statusbar::StatusbarService service;
    ServiceIdentifier<statusbar::StatusbarService> sidStatus{"statusbar.specs"};
    ServiceIdentifier<workbench::ICodeEditorService> sidCode{"codeEditorService"};

    const auto accessor = makeAccessor({{sidStatus.name(), &service}}); // 无 codeEditorService：走兜底文案
    workbench::EditorStatusContribution contrib(accessor);

    const auto specs = service.specs();
    REQUIRE(specs.size() == 6);

    // 按 id 索引，断言每项 name/text/command/alignment/priority（priority 基准浮点 ×10）。
    auto find = [&](const QString &id) -> const workbench::ContributedStatus * {
        for (const auto &s : specs)
            if (s.id == id)
                return &s;
        return nullptr;
    };

    const struct
    {
        const char *id;
        const char *name;
        const char *text;
        const char *command;
        int priority;
    } expected[] = {
        {"status.editor.selection", "Editor Selection", "Ln 1, Col 1", "workbench.action.gotoLine", 1005},
        {"status.editor.indentation", "Editor Indentation", "Spaces: 4", "changeEditorIndentation", 1004},
        {"status.editor.encoding", "Editor Encoding", "UTF-8", "workbench.action.editor.changeEncoding", 1003},
        {"status.editor.eol", "Editor End of Line", "LF", "workbench.action.editor.changeEOL", 1002},
        {"status.editor.mode", "Editor Language", "Plain Text", "workbench.action.editor.changeLanguageMode", 1001},
        {"status.editor.info", "File Information", "", "", 1000},
    };
    for (const auto &e : expected)
    {
        const auto *s = find(QString::fromLatin1(e.id));
        REQUIRE(s != nullptr);
        CHECK(s->alignment == workbench::StatusbarAlignment::RIGHT);
        CHECK(s->priority == e.priority);
        CHECK(s->entry.name == QString::fromLatin1(e.name));
        CHECK(s->entry.text == QString::fromLatin1(e.text));
        CHECK(s->entry.command == QString::fromLatin1(e.command));
        CHECK(s->entry.ariaLabel == s->entry.text);
    }
    contrib.dispose();
    CHECK(service.specs().isEmpty());
}

TEST_CASE("statusbar-contrib: accessibilityService 契约（support 切换 / screen-reader 判定 / 事件）")
{
    // 无配置服务：configValue 走兜底 auto，support=Unknown → 非优化；四项 API 有确定行为。
    accessibility::AccessibilityService svc(nullptr);
    CHECK_FALSE(svc.isScreenReaderOptimized());
    CHECK_FALSE(svc.isMotionReduced());
    CHECK_FALSE(svc.isTransparencyReduced());
    CHECK(svc.getAccessibilitySupport() == accessibility::AccessibilitySupport::Unknown);
    CHECK_FALSE(svc.alwaysUnderlineAccessKeys());

    int fired = 0;
    auto sub = svc.onDidChangeScreenReaderOptimized()([&]() { ++fired; });
    CHECK_FALSE(svc.isScreenReaderOptimized());
    svc.setAccessibilitySupport(accessibility::AccessibilitySupport::Enabled);
    CHECK(fired == 1);
    CHECK(svc.isScreenReaderOptimized()); // auto + Enabled → 优化开启
    svc.setAccessibilitySupport(accessibility::AccessibilitySupport::Enabled);
    CHECK(fired == 1); // 无变化不发事件（对位基准）
    svc.setAccessibilitySupport(accessibility::AccessibilitySupport::Disabled);
    CHECK(fired == 2);
    CHECK_FALSE(svc.isScreenReaderOptimized());
    svc.dispose();
}

TEST_CASE("statusbar-contrib: accessibilityStatus 仅优化开启时登记 prominent 项")
{
    statusbar::StatusbarService service;
    accessibility::AccessibilityService a11y(nullptr);
    ServiceIdentifier<statusbar::StatusbarService> sidStatus{"statusbar.specs"};
    ServiceIdentifier<accessibility::IAccessibilityService> sidA11y{"accessibilityService"};
    const auto accessor = makeAccessor({{sidStatus.name(), &service}, {sidA11y.name(), &a11y}});

    workbench::AccessibilityStatusContribution contrib(accessor);
    CHECK(service.spec(QStringLiteral("status.editor.screenReaderMode")) == nullptr); // 默认非优化：不登记

    a11y.setAccessibilitySupport(accessibility::AccessibilitySupport::Enabled);
    const auto *s = service.spec(QStringLiteral("status.editor.screenReaderMode"));
    REQUIRE(s != nullptr);
    CHECK(s->entry.name == QStringLiteral("Screen Reader Mode"));
    CHECK(s->entry.text == QStringLiteral("Screen Reader Optimized"));
    CHECK(s->entry.command == QStringLiteral("showEditorScreenReaderNotification"));
    CHECK(s->entry.kind == workbench::StatusbarEntryKind::Prominent);
    CHECK(s->alignment == workbench::StatusbarAlignment::RIGHT);
    CHECK(s->priority == 1006);

    a11y.setAccessibilitySupport(accessibility::AccessibilitySupport::Disabled);
    CHECK(service.spec(QStringLiteral("status.editor.screenReaderMode")) == nullptr); // 关闭即撤销
    contrib.dispose();
}
