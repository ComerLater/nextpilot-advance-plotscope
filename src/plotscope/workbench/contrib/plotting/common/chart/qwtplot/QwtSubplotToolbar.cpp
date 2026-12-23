#include "QwtSubplotToolbar.h"

#include "DockAreaWidget.h"
#include "DockAreaTitleBar.h"
#include "DockWidget.h"

#include <QCoreApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QSizePolicy>

#include <algorithm>

namespace nextpilot::plotscope::qwtplot {

QwtSubplotToolbar::QwtSubplotToolbar(ads::CDockWidget *parent) : QWidget(parent), m_dock(parent)
{
    // QSS 类名选择器不匹配带命名空间的 C++ 类，故用 objectName 精确定位。
    setObjectName(QStringLiteral("qwtSubplotToolbar"));
    setAttribute(Qt::WA_StyledBackground, true);
    setMinimumHeight(28);
    setMaximumHeight(30);
    setMouseTracking(true);
    setCursor(Qt::OpenHandCursor);

    auto *root = new QHBoxLayout(this);
    root->setContentsMargins(2, 2, 2, 2);
    root->setSpacing(0);

    auto *leadSpacer = new QSpacerItem(40, 20, QSizePolicy::Fixed, QSizePolicy::Minimum);
    root->addItem(leadSpacer);

    auto *titleHost = new QWidget(this);
    titleHost->setMouseTracking(true);
    auto *titleLayout = new QHBoxLayout(titleHost);
    titleLayout->setContentsMargins(0, 0, 0, 0);
    titleLayout->setSpacing(0);
    titleLayout->addStretch(1);

    m_label = new QLabel(QStringLiteral("..."), titleHost);
    m_label->setObjectName(QStringLiteral("qwtSubplotTitleLabel"));
    m_label->setAlignment(Qt::AlignCenter);
    m_label->installEventFilter(this);
    titleLayout->addWidget(m_label);

    m_rename = new QLineEdit(titleHost);
    m_rename->setObjectName(QStringLiteral("qwtSubplotRenameEdit"));
    m_rename->setAccessibleName(QStringLiteral("Plot name"));
    m_rename->setAlignment(Qt::AlignCenter);
    m_rename->setCursor(Qt::IBeamCursor);
    m_rename->setFixedWidth(300);
    m_rename->hide();
    m_rename->installEventFilter(this);
    titleLayout->addWidget(m_rename);
    titleLayout->addStretch(1);
    root->addWidget(titleHost, 1);

    auto *buttons = new QWidget(this);
    buttons->setMouseTracking(true);
    buttons->setFixedWidth(90);
    auto *buttonLayout = new QHBoxLayout(buttons);
    buttonLayout->setContentsMargins(0, 0, 0, 0);
    buttonLayout->setSpacing(0);
    buttonLayout->addStretch(1);

    auto makeButton = [this, buttons](const QString &tip) {
        auto *btn = new QPushButton(buttons);
        btn->setFixedSize(24, 24);
        btn->setIconSize(QSize(20, 20));
        btn->setFocusPolicy(Qt::NoFocus);
        btn->setFlat(true);
        btn->setToolTip(tip);
        btn->setCursor(Qt::PointingHandCursor);
        return btn;
    };

    m_splitH = makeButton(QStringLiteral("左右拆分"));
    m_splitH->setObjectName(QStringLiteral("qwtSubplotSplitH"));
    m_splitV = makeButton(QStringLiteral("上下拆分"));
    m_splitV->setObjectName(QStringLiteral("qwtSubplotSplitV"));
    m_fullscreenBtn = makeButton(QStringLiteral("全屏"));
    m_fullscreenBtn->setObjectName(QStringLiteral("qwtSubplotFullscreen"));
    buttonLayout->addWidget(m_splitH);
    buttonLayout->addWidget(m_splitV);
    buttonLayout->addWidget(m_fullscreenBtn);
    root->addWidget(buttons);

    m_closeBtn = makeButton(QStringLiteral("关闭子图"));
    m_closeBtn->setObjectName(QStringLiteral("qwtSubplotClose"));
    root->addWidget(m_closeBtn);

    connect(m_splitH, &QPushButton::clicked, this, [this] { Q_EMIT splitRequested(Qt::Horizontal); });
    connect(m_splitV, &QPushButton::clicked, this, [this] { Q_EMIT splitRequested(Qt::Vertical); });
    connect(m_fullscreenBtn, &QPushButton::clicked, this, &QwtSubplotToolbar::fullscreenRequested);
    connect(m_closeBtn, &QPushButton::clicked, this, &QwtSubplotToolbar::closeRequested);
    connect(m_rename, &QLineEdit::returnPressed, this, &QwtSubplotToolbar::commitRename);
    connect(m_rename, &QLineEdit::textChanged, this, &QwtSubplotToolbar::updateRenameEditWidth);

    applyColors(QColor(0xff, 0xff, 0xff), QColor(0x3a, 0x3a, 0x3a));
    updateButtonVisibility();
}

void QwtSubplotToolbar::setTitle(const QString &title) { m_label->setText(title); }

QString QwtSubplotToolbar::title() const { return m_renameActive ? m_rename->text() : m_label->text(); }

void QwtSubplotToolbar::setFullscreen(bool on)
{
    m_fullscreen = on;
    refreshIcons();
    updateButtonVisibility();
}

void QwtSubplotToolbar::applyColors(const QColor &background, const QColor &ink)
{
    m_background = background;
    m_ink = ink;
    const bool lightBackground = background.lightness() > 128;
    const QString chrome = lightBackground ? QStringLiteral("#e2e2e2") : QStringLiteral("#30363d");
    setStyleSheet(QStringLiteral("QWidget#qwtSubplotToolbar { background: %1; border-bottom: 1px solid %2; }"
                                 "QWidget#qwtSubplotToolbar QLabel { color: %3; background: transparent; }"
                                 "QWidget#qwtSubplotToolbar QLineEdit { color: %3; background: %1; "
                                 "border: 1px solid %2; border-radius: 2px; padding: 0 4px; }"
                                 "QWidget#qwtSubplotToolbar QPushButton { background: transparent; border: none; }"
                                 "QWidget#qwtSubplotToolbar QPushButton:hover { background: %2; }")
                      .arg(background.name(), chrome, ink.name()));
    refreshIcons();
}

void QwtSubplotToolbar::refreshIcons()
{
    m_splitH->setIcon(makeIcon(IconKind::SplitHorizontal, m_ink));
    m_splitV->setIcon(makeIcon(IconKind::SplitVertical, m_ink));
    m_fullscreenBtn->setIcon(makeIcon(m_fullscreen ? IconKind::Collapse : IconKind::Expand, m_ink));
    m_closeBtn->setIcon(makeIcon(IconKind::Close, m_ink));
}

QIcon QwtSubplotToolbar::makeIcon(IconKind kind, const QColor &ink)
{
    QPixmap pix(24, 24);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(ink, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);

    const QRect box(4, 5, 16, 14);
    switch (kind)
    {
        case IconKind::Close:
            p.drawLine(7, 7, 17, 17);
            p.drawLine(17, 7, 7, 17);
            break;
        case IconKind::Expand:
            p.drawLine(9, 4, 4, 4);
            p.drawLine(4, 4, 4, 9);
            p.drawLine(15, 4, 20, 4);
            p.drawLine(20, 4, 20, 9);
            p.drawLine(9, 20, 4, 20);
            p.drawLine(4, 20, 4, 15);
            p.drawLine(15, 20, 20, 20);
            p.drawLine(20, 20, 20, 15);
            break;
        case IconKind::Collapse:
            p.drawLine(4, 9, 9, 9);
            p.drawLine(9, 9, 9, 4);
            p.drawLine(20, 9, 15, 9);
            p.drawLine(15, 9, 15, 4);
            p.drawLine(4, 15, 9, 15);
            p.drawLine(9, 15, 9, 20);
            p.drawLine(20, 15, 15, 15);
            p.drawLine(15, 15, 15, 20);
            break;
        case IconKind::SplitHorizontal:
            p.drawRect(box);
            p.drawLine(12, box.top(), 12, box.bottom());
            p.drawLine(15, 12, 19, 12);
            p.drawLine(17, 10, 17, 14);
            break;
        case IconKind::SplitVertical:
            p.drawRect(box);
            p.drawLine(box.left(), 12, box.right(), 12);
            p.drawLine(12, 15, 12, 19);
            p.drawLine(10, 17, 14, 17);
            break;
    }
    p.end();
    return QIcon(pix);
}

void QwtSubplotToolbar::updateButtonVisibility()
{
    m_fullscreenBtn->setVisible(m_hovered || m_fullscreen);
    m_splitH->setVisible(m_hovered && !m_fullscreen);
    m_splitV->setVisible(m_hovered && !m_fullscreen);
    m_closeBtn->setVisible(!m_fullscreen);
}

void QwtSubplotToolbar::mousePressEvent(QMouseEvent *event)
{
    if (m_dock && m_dock->dockAreaWidget())
    {
        // 用合成 (0, 0) 转发给 ADS 标题栏：拖拽浮窗按 QCursor::pos()-DragStartMousePosition 定位，
        // 0 起点使浮窗直接跟随光标，而不是被工具栏上的点击偏移。
        QMouseEvent fwd(QEvent::MouseButtonPress, QPointF(0, 0), event->globalPosition(), event->button(),
                        event->buttons(), event->modifiers());
        QCoreApplication::sendEvent(m_dock->dockAreaWidget()->titleBar(), &fwd);
        event->setAccepted(fwd.isAccepted());
    }
}

void QwtSubplotToolbar::mouseReleaseEvent(QMouseEvent *event)
{
    if (m_dock && m_dock->dockAreaWidget())
        QCoreApplication::sendEvent(m_dock->dockAreaWidget()->titleBar(), event);
}

void QwtSubplotToolbar::mouseMoveEvent(QMouseEvent *event)
{
    m_hovered = true;
    updateButtonVisibility();
    if (m_dock && m_dock->dockAreaWidget())
        QCoreApplication::sendEvent(m_dock->dockAreaWidget()->titleBar(), event);
    event->accept();
    QWidget::mouseMoveEvent(event);
}

void QwtSubplotToolbar::enterEvent(QEnterEvent *event)
{
    m_hovered = true;
    updateButtonVisibility();
    event->accept();
    QWidget::enterEvent(event);
}

void QwtSubplotToolbar::leaveEvent(QEvent *event)
{
    m_hovered = false;
    updateButtonVisibility();
    QWidget::leaveEvent(event);
}

bool QwtSubplotToolbar::eventFilter(QObject *object, QEvent *event)
{
    if (object == m_label && event->type() == QEvent::MouseButtonDblClick)
    {
        enterRenameMode();
        return true;
    }
    if (object == m_rename)
    {
        if (event->type() == QEvent::FocusOut)
            cancelRename();
        else if (event->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(event)->key() == Qt::Key_Escape)
        {
            cancelRename();
            return true;
        }
    }
    return QWidget::eventFilter(object, event);
}

void QwtSubplotToolbar::enterRenameMode()
{
    if (m_renameActive)
        return;
    m_renameActive = true;
    m_rename->setText(m_label->text());
    updateRenameEditWidth();
    m_label->hide();
    m_rename->show();
    m_rename->setFocus(Qt::OtherFocusReason);
    m_rename->setCursorPosition(m_rename->text().length());
}

void QwtSubplotToolbar::commitRename()
{
    if (!m_renameActive)
        return;
    // 先清标志：隐藏获得焦点的 QLineEdit 会触发 FocusOut，否则会重入 cancelRename。
    m_renameActive = false;
    const QString next = m_rename->text();
    m_rename->hide();
    m_label->setText(next);
    m_label->show();
    Q_EMIT titleChanged(next);
}

void QwtSubplotToolbar::cancelRename()
{
    if (!m_renameActive)
        return;
    m_renameActive = false;
    m_rename->hide();
    m_label->show();
}

void QwtSubplotToolbar::updateRenameEditWidth()
{
    constexpr int kDefaultWidth = 300;
    constexpr int kChromeReserve = 160;
    constexpr int kTextPadding = 24;
    const int textWidth = m_rename->fontMetrics().horizontalAdvance(m_rename->text()) + kTextPadding;
    const int maxWidth = std::max(kDefaultWidth, width() - kChromeReserve);
    m_rename->setFixedWidth(std::clamp(textWidth, kDefaultWidth, maxWidth));
}

} // namespace nextpilot::plotscope::qwtplot
