#pragma once

#include "workbench/browser/part.h"
#include "workbench/services/statusbar/browser/statusbar.h"
#include "platform/instantiation/common/instantiation.h"
#include "editor/browser/services/contribution.h"

#include <QHash>
#include <QList>
#include <QObject>
#include <QRect>
#include <QString>

#include <functional>

class QLabel;
class QStatusBar;
class QWidget;

namespace nextpilot::plotscope::workbench {
struct IStatusbarEntry;
}

// === StatusbarService 实现（基准 statusbarPart.ts 同文件的 StatusbarService 类）===
namespace nextpilot::plotscope::statusbar {

class StatusbarService;

// A8b-M3-a 3a-3：运行层动态条目（vscode.StatusBarItem 对位）。
// 模块/扩展不直接碰 IStatusbarEntry 声明表，经 StatusbarService::createStatusBarItem 拿句柄：
// show() = 以 id/name/alignment/priority 登记声明 + 推文案；hide() = 撤显示（可再 show）；
// dispose() = 撤显示并作废（幂等，作废后 show 拒）。文案变更 setText → updateStatus。
class StatusBarItem : public QObject
{
    Q_OBJECT
public:
    const QString id; // 动态生成（"dynamic.N"），不与声明键冲突
    QString name;     // 悬浮名（vscode.StatusBarItem.name）
    QString text;     // 当前文案
    QString tooltip;
    QString command; // 点击触发的命令 id
    workbench::StatusSide alignment = workbench::StatusSide::Right;
    int priority = 0;

    bool visible() const { return m_visible; }
    bool disposed() const { return m_disposed; }

    void show();
    void hide();
    void dispose();                      // 幂等
    void setText(const QString &t);      // 显示中直接 updateStatus
    void setTooltip(const QString &tip); // 声明期字段：显示中变更需 hide/show 生效
    void setCommand(const QString &cmd); // 同上

private:
    friend class StatusbarService;
    StatusBarItem(const QString &itemId, StatusbarService *service);
    StatusbarService *m_service = nullptr;
    bool m_visible = false;
    bool m_disposed = false;
};

class StatusbarService : public QObject, public nextpilot::plotscope::workbench::IStatusbarService
{
    Q_OBJECT
public:
    explicit StatusbarService(QObject *parent = nullptr);

    // 登记一个状态栏槽位。同 id 先声明者优先（与 contributes 数据面同口径）。
    void registerSpec(const workbench::IStatusbarEntry &spec);

    // A8b-M3-a 3a-3：vscode.window.createStatusBarItem(alignment, priority) 对位。
    // 句柄由本服务拥有（dispose 后失效），id 自动生成保证唯一；owner 语义归调用方记录。
    StatusBarItem *createStatusBarItem(workbench::StatusSide alignment, int priority = 0);

    // 撤销声明（hide/dispose 的底层）：未声明静默；文案一并撤。
    void unregisterSpec(const QString &id);
    // 按声明者整批撤（扩展卸载路径）。
    int unregisterSpecsByProvider(const QString &provider);

    // 已登记槽位；side 为空返回全部。同侧按 priority 升序、再按 id 稳定排序。
    QList<workbench::IStatusbarEntry> specs() const;
    QList<workbench::IStatusbarEntry> specsOf(workbench::StatusSide side) const;
    // 注意：返回内部存储指针，**同一次 registerSpec 之后即失效**（QHash 可能重排）。
    // 需要跨调用持有时用 specs()/specsOf() 拷值。
    const workbench::IStatusbarEntry *spec(const QString &id) const;

    // 推送常驻文案：未声明的 id 忽略（避免模块推野键污染状态栏）；文本未变不发信号。
    void updateStatus(const QString &id, const QString &text);

    // 当前常驻文案（未声明返回空串）。
    QString text(const QString &id) const;

    // 瞬时消息（原 QStatusBar::showMessage 的契约化入口）：工作台体按 durationMs 自行淡出。
    void flash(const QString &text, int durationMs = 3000);

    void clear();

    // --- workbench::IStatusbarService ---
    void updateEntry(const QString &id, const QString &text) override { updateStatus(id, text); }
    void flash(const QString &text) override { flash(text, 3000); }

Q_SIGNALS:
    void statusChanged(const QString &id, const QString &text);
    void statusSpecDeclared(const nextpilot::plotscope::workbench::IStatusbarEntry &spec);
    void statusSpecRemoved(const QString &id);
    void statusFlashed(const QString &text);

private:
    QHash<QString, workbench::IStatusbarEntry> m_specs;
    QHash<QString, QString> m_text;
    QList<StatusBarItem *> m_dynamicItems; // 本服务拥有，clear/dispose 释放
    int m_dynamicCounter = 0;
};

} // namespace nextpilot::plotscope::statusbar

namespace nextpilot::plotscope::workbench {

// Statusbar 部件（VSCode `src/vs/workbench/browser/parts/statusbar/statusbarPart.ts`）。
//
// 状态栏本体由 QMainWindow 持有，本部件接管读数与写入面（VSCode `IStatusbarService`
// 的工作台内实现）：提示文本、左右条目挂载都在这里，工作台外不再直接摸 QStatusBar。
class StatusbarPart : public Part
{
public:
    StatusbarPart();

    void attach(QStatusBar *bar);
    QStatusBar *bar() const { return m_bar; }
    // 接上状态真源（Workbench::StatusbarService）：声明建条目、文本变化改 QLabel、
    // flash 落到消息区。条目归本部件（VSCode StatusbarPart 的 createStatusItem）。
    void watch(nextpilot::plotscope::statusbar::StatusbarService *service);
    // `contributes.statuses[].when` 求值器由工作台注入；上下文变化后调 refreshVisibility。
    using WhenEvaluator = std::function<bool(const QString &)>;
    void setWhenEvaluator(WhenEvaluator evaluator) { m_whenEvaluator = std::move(evaluator); }
    void refreshVisibility();

    bool visible() const;
    // 窗口坐标系下的矩形（无状态栏时为空矩形）。
    QRect rectIn(QWidget *window) const;

    // --- IStatusbarService（工作台内实现面）---
    void showMessage(const QString &text, int timeoutMs = 0);
    void clearMessage();
    void addWidget(QWidget *widget, int stretch = 0);
    void addPermanentWidget(QWidget *widget, int stretch = 0);
    void removeWidget(QWidget *widget);

protected:
    QWidget *createContent(QWidget *parent) override;

private:
    void declareItem(const nextpilot::plotscope::workbench::IStatusbarEntry &spec);
    void removeItem(const QString &id);
    void relayout();
    bool specVisible(const nextpilot::plotscope::workbench::IStatusbarEntry &spec) const;

    QStatusBar *m_bar = nullptr;                                            // 借用，QMainWindow 拥有
    nextpilot::plotscope::statusbar::StatusbarService *m_service = nullptr; // 借用，Workbench 拥有
    QHash<QString, QLabel *> m_labels;                                      // 条目真源在本部件
    WhenEvaluator m_whenEvaluator;                                          // 空 = 不评估，全部显示
};

} // namespace nextpilot::plotscope::workbench

// 服务标识（对位 VSCode 各服务文件内 Extensions 常量；去 k 前缀）。
namespace nextpilot::plotscope::workbench {
namespace Extensions {
constexpr ::nextpilot::plotscope::instantiation::ServiceIdentifier<::nextpilot::plotscope::statusbar::StatusbarService>
    StatusbarSpecs{"statusbar.specs"};
} // namespace Extensions
} // namespace nextpilot::plotscope::workbench
