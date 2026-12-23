#pragma once

#include "PlotDocument.h"
#include "workbench/common/editor/editorInput.h"
#include "base/common/actions.h" // base::IAction（右键菜单项，对位基准 IAction[]）
#include "FilterOps.h"           // uischema::FilterOps（派生曲线注入契约，不反向依赖 scripting）

#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QVector>
#include <QWidget>

#include <QMetaObject>

#include <deque>
#include <functional>
#include <memory>
#include <vector>

class QEvent;
class QPoint;
class QFocusEvent;
class QContextMenuEvent;
class QMimeData;
class QDragEnterEvent;
class QDragMoveEvent;
class QDropEvent;
class QLabel;
class QTabWidget;

namespace nextpilot::plotscope::workbench {
class IThemeService;
}
namespace nextpilot::plotscope::plot {
class PlaybackEngine;
class TimelineWidget;
class ViewState;
}
namespace nextpilot::plotscope::qwtplot {
class QwtSubplotPage;
class QwtSubplotWidget;
}

namespace nextpilot::plotscope::plot {

// 绘图页控件：内容区是绘图页签（Qwt/ADS 页容器），文档数据内存持有。
// .psplot 只作为 customEditor 资源被读取/写回，不把原始 JSON 摊成文本编辑区。
// 纯视图 + 直接解析文档 JSON 调 qwtplot，不经过意图注册、数据集门面或命令表。
class PlotEditorWidget final : public QWidget
{
    Q_OBJECT
public:
    // 文档模型由外部（PlotDocumentInput，经 provider）注入并共享；不传时视图自建一份
    // 独立模型并从 resource 读盘，保证单独构造控件（如测试）仍然可用。
    PlotEditorWidget(nextpilot::plotscope::workbench::IThemeService *theme,
                     const nextpilot::plotscope::workbench::IResourceEditorInput &ref, QWidget *parent = nullptr,
                     std::shared_ptr<PlotDocument> document = nullptr);
    ~PlotEditorWidget() override;

    bool save();
    bool saveAs(const nextpilot::plotscope::workbench::IResourceEditorInput &ref);
    bool dirty() const;
    void setDirtyCallback(std::function<void(bool)> callback) { m_dirtyCallback = std::move(callback); }
    const nextpilot::plotscope::workbench::IResourceEditorInput &resource() const { return m_ref; }
    // 共享文档模型（同资源多视图指向同一对象，供测试与 provider 校验）。
    std::shared_ptr<PlotDocument> documentModel() const { return m_model; }

    // 当前页是否为 Qwt/ADS 容器（供宿主与测试确认真实渲染后端）。
    nextpilot::plotscope::qwtplot::QwtSubplotPage *currentQwtPage() const;
    // 页级联动偏好（PJ4 的 link X / 跨 subplot 游标同步；属偏好而非文档状态）。
    void setLinkX(bool enabled);
    bool linkX() const { return m_linkX; }
    void setCursorSync(bool enabled);
    bool cursorSync() const { return m_cursorSync; }
    // 应用级按键态：按住 X / Y 时滚轮只缩放对应轴（0 = 双轴）。
    void setZoomAxisLock(char axis);

    // 文档内绘图页签：一页 = 一个 Qwt/ADS 页容器，页签数即 pages 数（供 Ribbon 命令操作）。
    int plotPageCount() const;
    QString plotPageTitle(int index) const;
    void setCurrentPlotPage(int index);
    int currentPlotPage() const;

    // 焦点回调：widget 获得焦点时通知 provider 记为本会话的激活绘图页，
    // Ribbon 命令据此定位作用对象（不经过工作台的 Intent/命令总线）。
    void setFocusCallback(std::function<void(PlotEditorWidget *)> callback) { m_focusCallback = std::move(callback); }
    // 游标时间回调：悬停读数变化时上报当前 t（供状态栏 plot.axes.cursor 项显示）。
    void setCursorTimeCallback(std::function<void(double)> callback) { m_cursorTimeCallback = std::move(callback); }
    // 右键菜单（全 UI 统一机制）：注入 handler，经 IContextMenuService 弹菜单。
    // 传入菜单项（IAction[]），由 handler 构造 IContextMenuDelegate（基准 showContextMenu 的自定义 delegate 形态）。
    void setContextMenuHandler(std::function<void(const QPoint &screenPos, std::vector<base::IAction> actions)> handler)
    {
        m_contextMenuHandler = std::move(handler);
    }

    // 数据注入点（VSCode 契约内）：宿主按 datasetOrigin + table.column 提供通道数据。
    // 这是非拥有视图——返回的数组必须活得比本次渲染久（由调用方持有）；
    // 未注入时回落到内置 demo 采样，保证绘图页独立可用。
    // 用它替代老 ChannelView/DatasetId/AppContext 门面，不引入任何老架构依赖。
    struct ChannelData
    {
        QVector<double> time;
        QVector<double> value;
        bool valid() const { return !time.isEmpty() && time.size() == value.size(); }
    };
    using DataProvider = std::function<ChannelData(const QString &origin, const QString &table, const QString &column)>;
    void setDataProvider(DataProvider provider) { m_dataProvider = std::move(provider); }

    // 派生曲线能力注入点（uischema::FilterOps 纯 JSON 回调契约，不反向依赖 scripting）。
    // subplot 声明 derived: [{ source, filter, params, name }] 时按源通道取数后调用 applySeries 生成曲线。
    void setFilterOps(nextpilot::plotscope::uischema::FilterOps ops) { m_filterOps = std::move(ops); }

    // ---- Ribbon「绘图」页交互命令（作用于当前页 subplot）----
    // 显示组
    void setGridVisible(bool visible);
    void setBoxVisible(bool visible);
    void setLegendVisible(bool visible);
    // 显示开关的真实状态：ribbon 按钮的勾选态由这里回写（命令不自己记状态）。
    bool gridVisible() const;
    bool boxVisible() const;
    bool legendVisible() const;
    void autoScale();
    // 交互组（视口导航）——按钮式 + 库组件鼠标式（Zoomer/Panner/Picker）双入口
    void zoomIn();
    void zoomOut();
    void resetView();
    void setTool(const QString &tool); // pan / zoomIn / zoomOut 三态工具（老 plot.tool 对齐）
    QString tool() const { return m_tool; }
    // A/B 双游标测量（Ctrl+左键 / Ribbon 按钮），作用于当前 subplot
    void toggleAB();
    bool abEnabled() const;
    // 时间书签（Shift+左键 / Ribbon 按钮），作用于当前 subplot
    void addBookmark();
    int bookmarkCount() const;
    // 页面组
    void newPage();
    void closeCurrentPage();
    // 布局组
    void addSubplot();
    void removeSubplot();
    void setGridLayout(int rows, int cols);
    // 布局组只维护文档里的额外空 subplot 数（page.layout.extraSubplots），整页重渲染生效。
    void setExtraSubplotsForPage(int pageIndex, int extraSubplots);
    void splitHorizontal();
    void splitVertical();
    int subplotCount() const;
    // 图表类型组
    void setChartType(const QString &kind);
    // 当前页第一条曲线的点数（demo 固定 64；注入真实通道后为通道长度）。
    int currentSampleCount() const;
    // 数据晚到（如 ulg 打开/摄取完成）后重渲染当前文档；不改文档内容、不入撤销栈。
    void reloadDocument();
    // 以给定文档 JSON 装载本视图（新建未落盘文档时由 provider 注入初始内容，
    // 不经磁盘）。语义等同 loadFrom 的解析结果：整页重渲染并清脏态。
    void loadDocument(const QJsonObject &document);
    // 加载错误态：借条 onDidReject 的生产落点。显示错误诊断文本，空串清除。
    // 错误态与通道数据并存——旧数据仍可见，横幅只提示本次取数失败原因。
    void setLoadError(const QString &message);
    QString loadError() const { return m_loadError; }
    // 播放组：会话级时间游标 + 播放/暂停/循环/速率/步进（迁入的老 GUI 能力）。
    void setPlaybackRange(double lo, double hi);
    void play();
    void pause();
    void togglePlay();
    void setCurrentTime(double t);
    void stepForward(); // 按当前 step 前进一帧
    void setLooping(bool looping);
    void setPlaybackRate(double rate);
    bool isPlaying() const;
    bool isLooping() const;
    QObject *playbackEngine() const;
    // 播放范围按样本 X 首末接线；样本不足两点时置无效范围（时间条隐藏、播放头熄灭）。
    void syncPlaybackRange();
    bool hasPlaybackRange() const;
    // 当前页播放头的真实落点（无有效范围或无坐标系时为 false）。
    bool playheadActive() const;
    double playheadTime() const;
    // 视图撤销：视图范围状态的前进/回退（迁入的 ViewState 能力）。
    void recordViewState();
    bool undoViewState();
    bool canUndoView() const;
    // 工作区撤销：文档快照栈（页面增删/布局/图型切换的整步回退，纯契约内实现）。
    void pushDocumentUndo();
    bool undoDocument();
    bool canUndoDocument() const;
    // 网格选择弹窗：交互选 r×c 后套用当前页布局。
    void pickGridLayout();
    // 导出组
    bool exportPng(const QString &path);
    bool exportCsv(const QString &path);
    bool screenshot(const QString &path);

private slots:
    void applyTheme();

protected:
    void focusInEvent(QFocusEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    void markDirty(bool dirty);
    bool writeTo(const QString &path);
    // 绑定模型监听：内容通知 → 重渲染、脏态通知 → 转发回调、保存前钩子 → 回写 dockState。
    void attachModel();
    // 内容已被本视图修改：通知共享同一模型的其他视图重渲染。
    void notifyDocumentChanged();
    QJsonObject &doc() { return m_model->json(); }
    const QJsonObject &doc() const { return m_model->json(); }
    void renderDocument(const QJsonObject &doc);
    // 用 Qwt/ADS 渲染一页：逐 subplot 建 CDockWidget + QwtSubplotWidget，注入曲线与拖放，恢复 dockState。
    void renderQwtPage(nextpilot::plotscope::qwtplot::QwtSubplotPage *page, const QJsonObject &pageJson,
                       const QJsonObject &root, int pageIndex);
    // 给 Qwt 页注入拖放接收端：空白新建、已有 subplot 同源叠加/异源新建、series_mime 移动。
    void installQwtDropHandlers(nextpilot::plotscope::qwtplot::QwtSubplotPage *page);
    // 统一处理 Qwt 页的拖放 MIME：解码、series_mime 源 subplot 移除、再落地。
    void handleQwtDrop(const QMimeData *mime, nextpilot::plotscope::qwtplot::QwtSubplotPage *page,
                       const QString &targetSubplotId);
    // 按 subplot id 落地一条通道（id 为空表示投到空白新建）。
    void acceptChannelDropToQwt(nextpilot::plotscope::qwtplot::QwtSubplotPage *page, int datasetId,
                                const QString &table, const QString &column, const QString &targetSubplotId);
    // 右键拖两列新建 XY subplot（第一列作 X，第二列作 Y）。
    void acceptXYDropToQwt(nextpilot::plotscope::qwtplot::QwtSubplotPage *page, int datasetId, const QString &table1,
                           const QString &column1, const QString &table2, const QString &column2);
    // 把一组 subplot 写回当前页 root 并触发整页重渲染。
    void commitQwtSubplots(nextpilot::plotscope::qwtplot::QwtSubplotPage *page, const QJsonObject &root,
                           const QVector<QJsonObject> &subplots, int pageIndex);
    // 图例项右键菜单（改色/移除曲线），落到文档 JSON。
    void onLegendContextMenu(int pageIndex, const QString &subplotId, const QString &key, const QPoint &globalPos);
    // Qwt subplot 悬浮工具栏动作落到文档：内联重命名、单 subplot 关闭、单 subplot 拆分。
    void onQwtSubplotTitleChanged(int pageIndex, const QString &subplotId, const QString &title);
    void onQwtSubplotCloseRequested(int pageIndex, const QString &subplotId);
    void onQwtSubplotSplit(int pageIndex, const QString &sourceId, const QString &newId);
    // 右键菜单「左右/上下拆分」在 Qwt/ADS 页上对当前 subplot 真拆分（与 PJ4 悬浮工具栏同源）。
    void splitQwtSubplot(Qt::Orientation orientation, const QString &preferredId = QString());
    void recolorQwtSubplot(int pageIndex, const QString &subplotId);
    void removeQwtSeries(int pageIndex, const QString &subplotId, const QString &key);
    // 把当前各 Qwt/ADS 页的布局状态（saveState）写回文档 page.layout.dockState。
    void refreshDockStateToDocument();
    // 解析 subplot 的采样数据：有 datasetOrigin+channels 且注入了 provider 时用真实通道，
    // 否则回落 demo 采样。一个 subplot 声明多条通道时逐条返回（一条通道 = 一条曲线）。
    // 返回的指针指向 m_realData / m_sampleX / m_sampleY（本次渲染期有效）。
    struct SampleRef
    {
        const double *x = nullptr;
        const double *y = nullptr;
        qsizetype n = 0;
        QString name; // 曲线名：真实通道取 "table.column"，demo 取 "曲线 1"
    };
    QVector<SampleRef> resolveSamples(const QJsonObject &subplot);
    // 把当前主题的实色推给一个 Qwt/ADS 页（机制库只收实色，不反查主题服务）。
    void applyThemeToQwtPage(nextpilot::plotscope::qwtplot::QwtSubplotPage *page);
    // 把引擎当前时间写成各页的播放头（无有效范围时全部熄灭）。
    void applyPlayheadToPages();
    // 判断拖放 MIME 是否为本编辑器可接收的通道/曲线线协议。
    static bool canAcceptDrop(const QMimeData *mime);

    nextpilot::plotscope::workbench::IThemeService *m_theme = nullptr;
    QMetaObject::Connection m_themeConnection;
    nextpilot::plotscope::workbench::IResourceEditorInput m_ref;
    // 文档模型不在控件里私藏：来源/写回 .psplot，同资源多视图共享一份。
    std::shared_ptr<PlotDocument> m_model;
    int m_contentListenerId = 0;
    int m_dirtyListenerId = 0;
    int m_beforeSaveHookId = 0;
    QTabWidget *m_plotTabs = nullptr;
    // 播放控制：会话级引擎 + 底部时间条（迁入的老 GUI 能力，纯 Widgets）。
    PlaybackEngine *m_playback = nullptr;
    TimelineWidget *m_timeline = nullptr;
    // 视图状态撤销：按页记录视口范围（迁入的 ViewState 能力）。
    QVector<ViewState *> m_viewStates;
    // 工作区快照撤销栈：只存"变更前"的 QJsonObject（文档全部结构），上限 64 步。
    QVector<QJsonObject> m_documentUndo;
    // 一页一个视图控件，与 JSON 的 pages[] 一一对应；页签切换即换视图。
    // m_pageWidgets 指向页签内容控件；m_qwtPages 是每页的 Qwt/ADS 容器。
    QVector<QWidget *> m_pageWidgets;
    QVector<nextpilot::plotscope::qwtplot::QwtSubplotPage *> m_qwtPages;
    bool m_linkX = true;
    bool m_cursorSync = true;
    bool m_displayGrid = true;
    bool m_displayBox = true;
    bool m_displayLegend = false;
    char m_zoomAxisLock = 0;
    double m_qwtPlayhead = 0.0;
    bool m_qwtPlayheadActive = false;
    QVector<double> m_sampleX;
    QVector<double> m_sampleY;
    // 注入的真实通道数据：deque 尾部追加不搬动已有元素，QVector::constData() 指针稳定。
    std::deque<ChannelData> m_realData;
    DataProvider m_dataProvider;
    nextpilot::plotscope::uischema::FilterOps m_filterOps;
    QLabel *m_loadErrorLabel = nullptr; // 加载失败横幅（懒创建，位于 root 顶部）
    QString m_loadError;                // 当前错误文本（空=无错误），供查询与去重
    QString m_tool = QStringLiteral("pan");
    QString m_contextMenuSubplotId; // 最近一次右键命中的 subplot，供拆分命令定位
    struct ABState
    {
        bool enabled = false;
        double a = 0.0;
        double b = 0.0;
    };
    QVector<ABState> m_abStates;            // 与 m_pages 一一对应（每页一套 A/B）
    QVector<QVector<QVariant>> m_bookmarks; // 每页一组时间书签（VariantMap: t/label/selected）
    // 重建期间为 true：拆除旧页会触发 Qt 隐藏/聚焦事件 → 事件过滤器若此时访问
    // 正在析构的页容器会踩到失效对象。重建期间一律放行事件。
    bool m_rebuilding = false;
    std::function<void(bool)> m_dirtyCallback;
    std::function<void(PlotEditorWidget *)> m_focusCallback;
    std::function<void(double)> m_cursorTimeCallback;
    std::function<void(const QPoint &, std::vector<base::IAction>)> m_contextMenuHandler;
};

} // namespace nextpilot::plotscope::plot
