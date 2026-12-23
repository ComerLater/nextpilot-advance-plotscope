#pragma once

// 单个 subplot 顶部的悬浮工具栏（交互与界面参考 PlotJuggler 4 的 DockToolbar）：
//   - 标题双击内联重命名（Enter 提交，Esc / 失焦撤销）
//   - 鼠标悬停浮现「左右拆分 / 上下拆分 / 全屏 / 关闭」按钮
//   - 抓手光标 + 拖拽转发给 ADS 标题栏，保留 subplot 的拖动/浮动/重排
// 纯界面机制：不认识主题服务、数据集与 MIME，颜色由宿主经 applyColors 下发。

#include <QColor>
#include <QIcon>
#include <QWidget>

class QEnterEvent;
class QKeyEvent;
class QLabel;
class QLineEdit;
class QMouseEvent;
class QPushButton;

namespace ads {
class CDockWidget;
} // namespace ads

namespace nextpilot::plotscope::qwtplot {

class QwtSubplotToolbar : public QWidget
{
    Q_OBJECT
public:
    explicit QwtSubplotToolbar(ads::CDockWidget *parent);

    void setTitle(const QString &title);
    QString title() const;
    void setFullscreen(bool on);
    bool isFullscreen() const { return m_fullscreen; }
    void applyColors(const QColor &background, const QColor &ink);

    bool eventFilter(QObject *object, QEvent *event) override;

Q_SIGNALS:
    void titleChanged(const QString &title);
    void splitRequested(Qt::Orientation orientation);
    void fullscreenRequested();
    void closeRequested();

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    enum class IconKind
    {
        Expand,
        Collapse,
        Close,
        SplitHorizontal,
        SplitVertical
    };

    void enterRenameMode();
    void commitRename();
    void cancelRename();
    void updateRenameEditWidth();
    void updateButtonVisibility();
    void refreshIcons();
    static QIcon makeIcon(IconKind kind, const QColor &ink);

    ads::CDockWidget *m_dock = nullptr;
    QLabel *m_label = nullptr;
    QLineEdit *m_rename = nullptr;
    QPushButton *m_splitH = nullptr;
    QPushButton *m_splitV = nullptr;
    QPushButton *m_fullscreenBtn = nullptr;
    QPushButton *m_closeBtn = nullptr;
    QColor m_background;
    QColor m_ink;
    bool m_fullscreen = false;
    bool m_renameActive = false;
    bool m_hovered = false;
};

} // namespace nextpilot::plotscope::qwtplot
