#include "platform/contextview/browser/contextMenuService.h"

#include "platform/actions/common/actions.h"               // actions::IMenuService / MenuAction
#include "platform/contextkey/browser/contextKeyService.h" // ContextKeyService
#include "platform/commands/common/commands.h"             // ICommandService（action.trigger 执行命令）

#include <QAction>
#include <QApplication>
#include <QEvent>
#include <QEventLoop>
#include <QKeyEvent>
#include <QLayoutItem>
#include <QScreen>
#include <QToolButton>
#include <QVBoxLayout>

namespace nextpilot::plotscope::workbench {

// ---- ContextViewWidget：对位基准 ContextView DOM 浮层（contextView.ts）----
// 独立 QWidget（Qt::Popup 对位 DOM 浮层），内部用 ActionBar 渲染 delegate.getActions()
// （对位基准 ActionBar widget 是菜单项的真正 renderer，不是 QMenu）。

ContextViewWidget::ContextViewWidget(QWidget *parent) : QWidget(parent, Qt::Popup | Qt::FramelessWindowHint)
{
    setObjectName(QStringLiteral("contextView.widget"));
    m_layout = new QVBoxLayout(this);
    m_layout->setContentsMargins(2, 2, 2, 2);
    m_layout->setSpacing(0);
    // ActionBar 容器是本 widget：QAction parent 归它，生命周期随视图。
    m_actions = new base::ActionBar(this, this);
    setAttribute(Qt::WA_DeleteOnClose, false); // 生命周期由 handler 持有
}

ContextViewWidget::~ContextViewWidget() = default;

void ContextViewWidget::render(const std::vector<base::IAction> &actions, AnchorAlignment alignment)
{
    m_actions->clear();
    while (QLayoutItem *item = m_layout->takeAt(0))
        delete item->widget();

    const QList<QAction *> qas = m_actions->push(QList<base::IAction>(actions.begin(), actions.end()));
    for (QAction *qa : qas)
    {
        // QToolButton 承载基准 ActionBar 的 viewItem（QAction 是数据+触发器，需可见视图项）。
        auto *btn = new QToolButton(this);
        btn->setDefaultAction(qa);
        btn->setToolButtonStyle(Qt::ToolButtonTextOnly);
        btn->setAutoRaise(true);
        m_layout->addWidget(btn);
        connect(qa, &QAction::triggered, this, [this]() { m_cancelled = false; });
    }
    if (alignment == AnchorAlignment::RIGHT)
        setLayoutDirection(Qt::RightToLeft);
}

void ContextViewWidget::showAt(const QRect &anchor)
{
    QPoint pos = anchor.topLeft();
    pos.setY(anchor.bottom());
    QScreen *screen = QGuiApplication::primaryScreen();
    if (screen && pos.y() + sizeHint().height() > screen->availableGeometry().bottom())
        pos.setY(anchor.top() - sizeHint().height());
    move(pos);
    show();
    raise();
    activateWindow();
    setFocus();
}

int ContextViewWidget::actionCount() const { return m_actions ? m_actions->count() : 0; }

bool ContextViewWidget::eventFilter(QObject *watched, QEvent *event)
{
    // blockMouse：菜单外鼠标按下关闭（对位基准 ContextMenuHandler 的全屏 block div）。
    if (event->type() == QEvent::MouseButtonPress)
    {
        auto *w = qobject_cast<QWidget *>(watched);
        if (w && w != this && !isAncestorOf(w))
            close();
    }
    return QWidget::eventFilter(watched, event);
}

void ContextViewWidget::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape)
    {
        close();
        return; // 对位基准 onKeyDown Esc → hide(didCancel=true)
    }
    QWidget::keyPressEvent(event);
}

void ContextViewWidget::closeEvent(QCloseEvent *event)
{
    QWidget::closeEvent(event);
    Q_EMIT closed();
}

// ---- ContextMenuHandler：对位基准 contextMenuHandler.ts:45 ----

ContextMenuHandler::ContextMenuHandler(QObject *parent) : QObject(parent) {}

ContextMenuHandler::~ContextMenuHandler() { hideContextMenu(); }

bool ContextMenuHandler::showContextMenu(const IContextMenuDelegate &delegate)
{
    const auto actions = delegate.getActions();
    if (actions.empty())
        return false; // 对位基准：无动作直接返回 false

    hideContextMenu();
    m_view = new ContextViewWidget();
    m_view->render(actions, delegate.anchorAlignment());

    // blockMouse：对位基准把 block div 挂到 document，拦截全局 mousedown。
    if (delegate.blockMouse())
        qApp->installEventFilter(m_view);

    // 对位基准 showContextView(...) + onHide(didCancel) 事件回路。
    // C++ 承载（Promise→同步，dialogs §3.1 已登记）：模态 exec 保证 delegate 在菜单存活期有效，
    // 关闭后同步回调 delegate.onHide(didCancel)——否则栈 delegate 在非模态返回后即悬垂。
    m_view->showAt(delegate.getAnchor());
    // 事件回路：blockMouse/Esc/QAction 触发 → close → closed() → quit。
    // 对位基准 ContextView 的事件驱动 hide（C++ 承载 Promise→同步，dialogs §3.1）。
    QEventLoop loop;
    connect(m_view, &ContextViewWidget::closed, &loop, &QEventLoop::quit);
    loop.exec();

    const bool didCancel = m_view->wasCancelled();
    qApp->removeEventFilter(m_view);
    delegate.onHide(didCancel);
    delete m_view;
    m_view = nullptr;
    return true;
}

void ContextMenuHandler::hideContextMenu()
{
    if (m_view)
    {
        m_view->close();
        delete m_view;
        m_view = nullptr;
    }
}

// ---- ContextMenuService：对位基准 contextMenuService.ts:20 ----

ContextMenuService::ContextMenuService(actions::IMenuService *menuService,
                                       commands::ContextKeyService *contextKeyService,
                                       commands::ICommandService *commandService)
    : m_handler(new ContextMenuHandler(this)), m_menuService(menuService), m_contextKeyService(contextKeyService),
      m_commandService(commandService)
{
}

// 对位基准 ContextMenuMenuDelegate.transform（contextMenuService.ts:81-101）：
//   target = getFlatContextMenuActions(menuService.getMenuActions(menuId, cks, options))
//   return delegate.getActions ? Separator.join(delegate.getActions(), target) : target
// 本仓 MenuAction 摊平即 getFlatContextMenuActions 的结果；Separator 在 C++ 承载里
// 不产生视图项（ActionBar 无 separator 实体），故直接拼接：extra 在前、menu 项在后。
std::vector<base::IAction> ContextMenuService::transformActions(const IContextMenuMenuDelegate &delegate) const
{
    std::vector<base::IAction> result = delegate.getActions(); // prepend 额外项

    if (m_menuService && !delegate.menuId().isEmpty())
    {
        for (const auto &a : m_menuService->getMenuActions(delegate.menuId(), m_contextKeyService))
        {
            base::IAction action;
            action.id = a.command;
            action.text = a.label;
            // 对位基准 MenuItemAction.run → commandService.executeCommand(command.id)。
            commands::ICommandService *cmdSvc = m_commandService;
            action.trigger = [cmdSvc, id = a.command]() {
                if (cmdSvc)
                    (void)cmdSvc->executeCommand(id, QVariantMap{});
            };
            result.push_back(std::move(action));
        }
    }
    return result;
}

void ContextMenuService::showContextMenu(const IContextMenuDelegate &delegate)
{
    // 对位基准 contextMenuService.ts:56-72：handler 返回 didShow 时 fire show，
    // handler 的 onHide 内 fire hide。C++ 承载：模态事件回路，show 发生在回路前、
    // hide 在回路后；两事件都照基准各 fire 一次。
    const bool didShow = m_handler->showContextMenu(delegate);
    if (didShow)
        m_onShow.fire();
    m_onHide.fire();
}

void ContextMenuService::showContextMenu(const IContextMenuMenuDelegate &menuDelegate)
{
    // 对位基准 contextMenuService.ts:58：先 transform，再走与 IContextMenuDelegate 同一条 handler。
    struct Transformed final : IContextMenuDelegate
    {
        Transformed(const IContextMenuMenuDelegate &source_, std::vector<base::IAction> actions_)
            : source(source_), actions(std::move(actions_))
        {
        }
        const IContextMenuMenuDelegate &source;
        std::vector<base::IAction> actions;
        QRect getAnchor() const override { return source.getAnchor(); }
        std::vector<base::IAction> getActions() const override { return actions; }
        void onHide(bool didCancel) const override { source.onHide(didCancel); }
        AnchorAlignment anchorAlignment() const override { return source.anchorAlignment(); }
        bool blockMouse() const override { return source.blockMouse(); }
    } delegate(menuDelegate, transformActions(menuDelegate));
    showContextMenu(static_cast<const IContextMenuDelegate &>(delegate));
}

} // namespace nextpilot::plotscope::workbench
