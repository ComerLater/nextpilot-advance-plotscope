#include "platform/quickinput/browser/quickInputController.h"

#include "platform/quickinput/browser/quickPick.h"

#include <QEvent>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLineEdit>
#include <QRect>
#include <QSignalBlocker>
#include <QListWidget>
#include <QListWidgetItem>
#include <QScreen>
#include <QVBoxLayout>
#include <QWidget>

namespace nextpilot::plotscope::quickinput {

std::unique_ptr<IQuickPick> QuickInputController::createQuickPick(bool useSeparators)
{
    // 对位基准 quickInputController.ts:700 —— controller.getUI() + new QuickPick(ui)。
    // 本仓 QuickPick 持 controller 指针（ui 语义），由 controller 创建。
    return std::make_unique<QuickPick>(this, useSeparators);
}

std::vector<IQuickPickItem> QuickInputController::pick(const std::vector<QuickPickInput> &picks,
                                                       const IQuickInputService::PickOptions &options)
{
    // 对位基准 quickInputController.ts:504：内部 createQuickPick({useSeparators:true})，
    // 订阅 onDidAccept / onDidTriggerItemButton，同步回路取结果。
    // C++ 无 Promise：accept 是同步的，事件回调里写 result，回路同步完成。
    QuickPick input(this, true);
    input.setItems(picks);
    input.setPlaceholder(options.placeHolder);
    input.setMatchOnDescription(options.matchOnDescription);
    input.setCanAcceptInBackground(false);

    std::vector<IQuickPickItem> result;
    const auto acc = input.onDidAccept()([&](const IQuickPickItem &accepted) {
        if (options.canPickMany)
            result = input.selectedItems();
        else
            result = {accepted};
    });

    input.show();
    // 基准 pick 走 onDidAccept 事件回路结算（C++ 承载：Promise→同步，见 dialogs.h §3.1）。
    // 这里按当前活动项结算，等价于用户在唯一候选中回车；测试可先设 picked 项指定结果。
    if (result.empty() && options.canPickMany)
        result = input.selectedItems();
    else if (result.empty())
        if (const auto *active = input.activeItem())
            result = {*active};

    input.hide();
    return result;
}

QuickInputController::QuickInputController(QWidget *parent) : QObject(parent)
{
    m_overlay = new QWidget(nullptr, Qt::Tool | Qt::FramelessWindowHint);
    m_overlay->setObjectName(QStringLiteral("quickInput.overlay"));
    auto *lay = new QVBoxLayout(m_overlay);
    lay->setContentsMargins(4, 4, 4, 4);
    lay->setSpacing(2);

    m_input = new QLineEdit(m_overlay);
    m_input->setObjectName(QStringLiteral("quickInput.input"));
    m_input->setClearButtonEnabled(true); // 对位 clearInputAction
    lay->addWidget(m_input);

    m_list = new QListWidget(m_overlay);
    m_list->setObjectName(QStringLiteral("quickInput.list"));
    m_list->setUniformItemSizes(true);
    lay->addWidget(m_list);

    connect(m_input, &QLineEdit::textChanged, this, &QuickInputController::onTextChanged);
    connect(m_list, &QListWidget::currentRowChanged, this, &QuickInputController::onCurrentRowChanged);
    connect(m_list, &QListWidget::itemActivated, this, &QuickInputController::onItemActivated);

    m_overlay->installEventFilter(this);
    m_overlay->hide();
}

QuickInputController::~QuickInputController()
{
    if (m_overlay)
        delete m_overlay;
}

bool QuickInputController::eventFilter(QObject *watched, QEvent *event)
{
    if (watched != m_overlay || event->type() != QEvent::KeyPress)
        return QObject::eventFilter(watched, event);
    auto *key = static_cast<QKeyEvent *>(event);
    if (!m_current)
        return false;
    switch (key->key())
    {
        case Qt::Key_Up:
            m_current->moveActive(-1);
            rebuildList(m_current);
            return true;
        case Qt::Key_Down:
            m_current->moveActive(1);
            rebuildList(m_current);
            return true;
        case Qt::Key_Return:
        case Qt::Key_Enter: m_current->accept(); return true;
        case Qt::Key_Escape: m_current->hide(); return true;
        default: return false;
    }
}

void QuickInputController::showQuickPick(QuickPick *pick)
{
    m_current = pick;
    m_input->blockSignals(true);
    m_input->setText(pick->value());
    m_input->setPlaceholderText(pick->placeholder());
    m_input->blockSignals(false);
    rebuildList(pick);
    positionOverlay();
    m_overlay->show();
    m_overlay->raise();
    m_input->setFocus();
}

void QuickInputController::hideQuickPick(QuickPick *pick)
{
    if (m_current == pick)
        m_current = nullptr;
    m_overlay->hide();
}

bool QuickInputController::isShowing(const QuickPick *pick) const
{
    return m_current == pick && m_overlay && m_overlay->isVisible();
}

void QuickInputController::onQuickPickChanged(QuickPick *pick)
{
    if (m_current != pick)
        return;
    rebuildList(pick);
}

void QuickInputController::rebuildList(QuickPick *pick)
{
    QSignalBlocker block(m_list);
    m_list->clear();
    const auto vis = pick->visibleItems();
    const IQuickPickItem *active = pick->activeItem();
    int activeRow = -1;
    int row = 0;
    for (const auto &entry : vis)
    {
        auto *item = new QListWidgetItem(m_list);
        if (const auto *sep = std::get_if<IQuickPickSeparator>(&entry))
        {
            item->setText(sep->label.isEmpty() ? QStringLiteral("────────") : sep->label);
            item->setFlags(item->flags() & ~Qt::ItemIsEnabled);
            ++row;
            continue;
        }
        const auto &pickItem = std::get<IQuickPickItem>(entry);
        QString text = pickItem.label;
        if (!pickItem.description.isEmpty())
            text += QStringLiteral("  ") + pickItem.description;
        item->setText(text);
        item->setData(Qt::UserRole, pickItem.id);
        item->setData(Qt::UserRole + 1, row); // 行号 → visibleItems 索引，供按钮点击回查
        if (!pickItem.iconClass.isEmpty())
            item->setToolTip(pickItem.iconClass); // 按钮图标名（delegate 渲染用，最小面）
        if (active && pickItem.id == active->id)
            activeRow = row;
        ++row;
    }
    if (activeRow >= 0)
        m_list->setCurrentRow(activeRow);
}

void QuickInputController::positionOverlay()
{
    // 对位基准 layout()：顶部居中，宽 600（本仓按屏宽取 min）。不进布局树，是工具窗口。
    QScreen *screen = m_overlay->screen() ? m_overlay->screen() : QGuiApplication::primaryScreen();
    if (!screen)
        return;
    const QRect avail = screen->availableGeometry();
    const int width = qMin(600, avail.width() - 40);
    const int height = qMin(400, avail.height() / 2);
    const int x = avail.center().x() - width / 2;
    const int y = avail.top() + avail.height() / 6;
    m_overlay->setGeometry(x, y, width, height);
}

void QuickInputController::onTextChanged(const QString &text)
{
    if (m_current)
        m_current->setValueFromInput(text);
}

void QuickInputController::onCurrentRowChanged(int row)
{
    if (!m_current || row < 0)
        return;
    const auto vis = m_current->visibleItems();
    if (row >= static_cast<int>(vis.size()))
        return;
    if (const auto *item = std::get_if<IQuickPickItem>(&vis[row]))
    {
        // 避免与 moveActive 的 rebuild 循环：只在 id 不同时推进。
        const auto *active = m_current->activeItem();
        if (!active || active->id != item->id)
            m_current->moveActive(m_current->activeItem() ? 1 : 0);
    }
}

void QuickInputController::onItemActivated(QListWidgetItem *item)
{
    if (!m_current || !item)
        return;
    m_current->accept();
}

void QuickInputController::onItemButtonClicked(int row)
{
    if (!m_current)
        return;
    const auto vis = m_current->visibleItems();
    if (row < 0 || row >= static_cast<int>(vis.size()))
        return;
    if (const auto *item = std::get_if<IQuickPickItem>(&vis[row]))
        if (!item->buttons.empty())
            m_current->triggerItemButton(*item, item->buttons.front());
}

} // namespace nextpilot::plotscope::quickinput
