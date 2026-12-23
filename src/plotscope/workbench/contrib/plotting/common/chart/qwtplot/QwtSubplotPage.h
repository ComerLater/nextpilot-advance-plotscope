#pragma once

// 页级 ADS 容器：一页一个子 ads::CDockManager，每个 subplot 一个 ads::CDockWidget
// 承载 QwtSubplotWidget。subplot 的拖拽/浮动/重排/持久化全部由 ADS 承担；
// Qwt 只负责单个 subplot 内的绘图与坐标交互。
// 与工作台顶层 CDockManager 分属不同窗口层级：子管理器挂在页签 content widget 内，
// 不注册进顶层 dockWidgetsMap()，避免浮动拖拽与焦点高亮互相干扰。

#include "QwtChartItem.h"

#include <QByteArray>
#include <QColor>
#include <QPointer>
#include <QString>
#include <QVector>
#include <QWidget>

#include <functional>
#include <vector>

class QDragEnterEvent;
class QDropEvent;
class QLabel;
class QMimeData;

namespace ads {
class CDockManager;
class CDockWidget;
class CDockAreaWidget;
} // namespace ads

namespace nextpilot::plotscope::qwtplot {

class QwtSubplotToolbar;
class QwtSubplotWidget;

class QwtSubplotPage : public QWidget
{
    Q_OBJECT
public:
    explicit QwtSubplotPage(QWidget *parent = nullptr);
    ~QwtSubplotPage() override;

    // subplot 管理：id 为文档内稳定标识（对应文档 subplot.id）；同名 id 覆盖。
    ads::CDockWidget *addSubplot(const QString &id, const QString &title);
    bool removeSubplot(const QString &id);
    void clearSubplots();
    // PJ4 悬浮工具栏动作：单 subplot 左右/上下拆分、单 subplot 全屏切换。
    QString splitSubplot(const QString &id, Qt::Orientation orientation);
    void toggleFullscreen(const QString &id);
    bool isFullscreen() const { return !m_fullscreenDock.isNull(); }
    // 宿主提供新 subplot id 分配（None 时页内自动生成稳定 id）。
    using SubplotCreator = std::function<QString(const QString &title)>;
    void setSubplotCreator(SubplotCreator creator) { m_subplotCreator = std::move(creator); }
    int subplotCount() const;
    QVector<QwtSubplotWidget *> subplots() const;
    QwtSubplotWidget *subplotById(const QString &id) const;
    QString subplotIdOf(const QwtSubplotWidget *widget) const;
    // 全局坐标命中 subplot（右键菜单等场景），未命中返回空串；activeSubplotId 给出兜底目标。
    QString subplotIdAtGlobal(const QPoint &globalPos) const;
    QString activeSubplotId() const;
    ads::CDockManager *dockManager() const { return m_dock; }

    // 布局持久化：ADS saveState/restoreState。restore 只恢复位置/尺寸/浮动，
    // 曲线集合由宿主按文档逐 subplot 重新注入。
    QByteArray saveDockState() const;
    bool restoreDockState(const QByteArray &state);

    // 页级联动（PJ4 的 link X 与跨 subplot 游标同步）
    void setLinkX(bool enabled);
    bool linkX() const { return m_linkX; }
    void setCursorSync(bool enabled);
    bool cursorSync() const { return m_cursorSync; }
    void setPlayhead(double x, bool visible);
    void setAB(double a, double b, bool visible);
    void setBookmarks(const QVector<double> &times);

    // 主题色统一下发到本页全部 subplot。
    void applyColors(const QColor &background, const QColor &ink, const QColor &grid, const QColor &cursor);
    void setTool(const QString &tool);
    void setZoomAxisLock(char axis);
    void setDisplayFlags(bool grid, bool box, bool legend);
    void setViewState(const QByteArray &state);

    // 拖放：由宿主注入 MIME 判定与落地逻辑，页面本身不认识 channel_mime / series_mime。
    //   - 空白页投放 → 新建 subplot（handler 收 QwtSubplotPage*）
    //   - 已有 subplot 投放 → 叠加曲线（handler 收目标 QwtSubplotWidget*）
    using DropAcceptor = std::function<bool(const QMimeData *)>;
    using DropHandler = std::function<void(const QMimeData *, QwtSubplotPage *)>;
    using SubplotDropHandler = std::function<void(const QMimeData *, QwtSubplotWidget *)>;
    void setDropAcceptor(DropAcceptor acceptor) { m_dropAcceptor = std::move(acceptor); }
    void setDropHandler(DropHandler handler) { m_dropHandler = std::move(handler); }
    void setSubplotDropHandler(SubplotDropHandler handler) { m_subplotDropHandler = std::move(handler); }

    // 空页投放引导占位：无任何 subplot 时显示，提示左键拖入/右键拖两列建 XY。
    void setPlaceholderText(const QString &text);

    // 单个 subplot 内某条曲线改色（图例项右键改色落地）。
    void setSeriesInk(const QString &subplotId, const QString &key, const QColor &ink);
    // 为某个 subplot 切换特殊图表（chartType 为空恢复曲线坐标系）。
    void setSubplotChart(const QString &subplotId, const QString &chartType, const QwtChartSpec &spec);
    QString subplotChartType(const QString &subplotId) const;
    // 工具栏标题设置（宿主加载文档标题时也可显式同步）。
    void setSubplotTitle(const QString &subplotId, const QString &title);

Q_SIGNALS:
    // 图例项右键转发，附带所属 subplot id，宿主据此弹菜单改色/移除。
    void legendContextMenu(const QString &subplotId, const QString &key, const QPoint &globalPos);
    // 悬浮工具栏动作转发，宿主据此把标题/拆分/关闭落到文档。
    void subplotTitleChanged(const QString &subplotId, const QString &title);
    void subplotSplit(const QString &sourceId, const QString &newId);
    void subplotCloseRequested(const QString &subplotId);

protected:
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    struct Entry
    {
        QString id;
        ads::CDockWidget *dock = nullptr;
        QwtSubplotWidget *widget = nullptr;
        QwtSubplotToolbar *toolbar = nullptr;
    };
    ads::CDockWidget *createEntry(const QString &id, const QString &title);
    Entry *findEntry(const QString &id);
    const Entry *findEntry(const QString &id) const;
    QwtSubplotWidget *subplotAt(const QPoint &pos) const;
    void onXRangeChanged(double lo, double hi, QwtSubplotWidget *source);
    void onCursorMoved(double x, QwtSubplotWidget *source);
    void updatePlaceholder();
    void exitFullscreen();

    ads::CDockManager *m_dock = nullptr;
    ads::CDockAreaWidget *m_firstArea = nullptr;
    QLabel *m_placeholder = nullptr;
    std::vector<Entry> m_entries;
    QColor m_background = QColor(0x10, 0x16, 0x1c);
    QColor m_ink = QColor(0x4f, 0xc3, 0xff);
    QColor m_gridInk = QColor(0x30, 0x39, 0x46);
    QColor m_cursorInk = QColor(0xff, 0x00, 0x80);
    QString m_tool = QStringLiteral("pan");
    bool m_gridVisible = true;
    bool m_boxVisible = true;
    bool m_legendVisible = false;
    char m_zoomAxisLock = 0;
    bool m_linkX = true;
    bool m_cursorSync = true;
    double m_abA = 0.0;
    double m_abB = 0.0;
    bool m_abVisible = false;
    QVector<double> m_bookmarks;
    bool m_syncing = false; // 抑制 link X / 游标同步回环
    DropAcceptor m_dropAcceptor;
    DropHandler m_dropHandler;
    SubplotDropHandler m_subplotDropHandler;
    SubplotCreator m_subplotCreator;
    QPointer<ads::CDockWidget> m_fullscreenDock;
    QVector<QPointer<ads::CDockWidget>> m_hiddenByFullscreen;
    int m_generatedIdSeq = 0;
};

} // namespace nextpilot::plotscope::qwtplot
