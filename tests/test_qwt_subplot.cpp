// Qwt subplot 承载层契约测试：单画布绘图/交互 + ADS 页容器拖拽/持久化。
// 与 fastplot 测试同理：Widgets 侧单独成可执行文件，offscreen 下跑。
#include <QwtSubplotPage.h>
#include <QwtSubplotToolbar.h>
#include <QwtSubplotWidget.h>

#include "DockManager.h"
#include "DockWidget.h"

#include <QApplication>
#include <QColor>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QEnterEvent>
#include <QImage>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMimeData>
#include <QMouseEvent>
#include <QPoint>
#include <QPushButton>
#include <QVector>

#include <cstdio>
#include <cstdlib>

#include "doctest_compat.h"

namespace {

using namespace nextpilot::plotscope::qwtplot;

QVector<double> linspace(int n, double lo, double hi)
{
    QVector<double> out(n);
    for (int i = 0; i < n; ++i)
        out[i] = lo + (hi - lo) * i / (n - 1);
    return out;
}

} // namespace

TEST_CASE("qwt subplot widget")
{
    static char _arg0[] = "test";
    static char *_argv[] = {_arg0};
    int _argc = 1;
    QApplication app(_argc, _argv);

    QwtSubplotWidget subplot;
    subplot.resize(480, 300);
    CHECK(subplot.seriesCount() == 0);

    const QVector<double> x = linspace(32, 0.0, 10.0);
    QVector<double> y(x.size());
    for (int i = 0; i < x.size(); ++i)
        y[i] = qSin(x.at(i));

    // 三种样式都真的建出曲线，长度不等/空输入被拒绝。
    CHECK(!subplot.setSeries(QStringLiteral("bad"), QVector<double>{1, 2}, QVector<double>{1}, SeriesStyle::Lines,
                             QColor(Qt::red)));
    CHECK(!subplot.setSeries(QStringLiteral("empty"), {}, {}, SeriesStyle::Lines, QColor(Qt::red)));
    CHECK(subplot.setSeries(QStringLiteral("s1"), x, y, SeriesStyle::Lines, QColor(0x4f, 0xc3, 0xff)));
    CHECK(subplot.setSeries(QStringLiteral("s2"), x, y, SeriesStyle::Scatter, QColor(0xff, 0xaa, 0x00)));
    CHECK(subplot.setSeries(QStringLiteral("s3"), x, y, SeriesStyle::Steps, QColor(0x55, 0xff, 0x88)));
    CHECK(subplot.seriesCount() == 3);
    CHECK(subplot.seriesKeys().contains(QStringLiteral("s1")));
    // 同 key 覆盖不增条数
    CHECK(subplot.setSeries(QStringLiteral("s1"), x, y, SeriesStyle::Sticks, QColor(0x4f, 0xc3, 0xff)));
    CHECK(subplot.seriesCount() == 3);

    // 显示开关双向
    CHECK(subplot.gridVisible());
    subplot.setGridVisible(false);
    CHECK(!subplot.gridVisible());
    subplot.setGridVisible(true);
    CHECK(subplot.gridVisible());
    subplot.setLegendVisible(true);
    CHECK(subplot.legendVisible());
    subplot.setLegendVisible(false);
    CHECK(!subplot.legendVisible());
    subplot.setBoxVisible(false);
    CHECK(!subplot.boxVisible());
    subplot.setBoxVisible(true);
    CHECK(subplot.boxVisible());

    // 曲线显隐与图例回写
    subplot.setSeriesVisible(QStringLiteral("s1"), false);
    CHECK(!subplot.seriesVisible(QStringLiteral("s1")));
    subplot.setSeriesVisible(QStringLiteral("s1"), true);
    CHECK(subplot.seriesVisible(QStringLiteral("s1")));

    // 真实绘制：不是空跑。1.5px 曲线在不同 offscreen 渲染后端下抗锯齿混合比例不同，
    // 精确色距易受 CI 环境波动；改为检测「彩色像素」——背景/网格/刻度都是近灰，
    // 而三条曲线都是高饱和度色，即便只有部分覆盖，通道极差仍显著，跨平台稳定。
    subplot.autoScale();
    subplot.show();
    subplot.repaint();
    QApplication::processEvents();
    const QImage img = subplot.grab().toImage();
    CHECK(!img.isNull());
    bool hasInk = false;
    for (int py = 0; py < img.height() && !hasInk; ++py)
        for (int px = 0; px < img.width(); ++px)
        {
            const QColor c = img.pixelColor(px, py);
            const int chroma = qMax(qMax(c.red(), c.green()), c.blue()) - qMin(qMin(c.red(), c.green()), c.blue());
            if (chroma > 60)
            {
                hasInk = true;
                break;
            }
        }
    CHECK(hasInk);

    // 视口状态往返
    subplot.setXRange(2.0, 8.0);
    subplot.setYRange(-1.5, 1.5);
    const QByteArray state = subplot.saveViewState();
    subplot.setXRange(0.0, 1.0);
    CHECK(subplot.restoreViewState(state));
    const QRectF restored = subplot.viewRect();
    CHECK(restored.left() == 2.0);
    CHECK(restored.right() == 8.0);
    CHECK(!subplot.restoreViewState(QByteArray()));

    // 十字光标逐曲线读数：线性插值与显隐、范围外不外推。
    {
        QwtSubplotWidget tracker;
        const QVector<double> tx{0.0, 2.0, 4.0};
        const QVector<double> ty{0.0, 4.0, 8.0};
        CHECK(tracker.setSeries(QStringLiteral("linear"), tx, ty, SeriesStyle::Lines, QColor(Qt::cyan)));
        CHECK(tracker.setSeries(QStringLiteral("double"), tx, QVector<double>{10.0, 14.0, 18.0}, SeriesStyle::Lines,
                                QColor(Qt::yellow)));
        const QString at1 = tracker.trackerText(1.0);
        CHECK(at1.contains(QStringLiteral("linear")));
        CHECK(at1.contains(QStringLiteral("2")));
        CHECK(at1.contains(QStringLiteral("double")));
        CHECK(at1.contains(QStringLiteral("12")));
        CHECK(tracker.trackerText(-1.0).isEmpty());
        CHECK(tracker.trackerText(5.0).isEmpty());
        tracker.setSeriesVisible(QStringLiteral("double"), false);
        CHECK(!tracker.trackerText(1.0).contains(QStringLiteral("double")));
    }

    // 删除与清空
    CHECK(subplot.removeSeries(QStringLiteral("s2")));
    CHECK(!subplot.removeSeries(QStringLiteral("s2")));
    CHECK(subplot.seriesCount() == 2);
    subplot.clearSeries();
    CHECK(subplot.seriesCount() == 0);
}

TEST_CASE("qwt subplot page")
{
    static char _arg0[] = "test";
    static char *_argv[] = {_arg0};
    int _argc = 1;
    QApplication app(_argc, _argv);

    QwtSubplotPage page;
    page.resize(900, 600);
    CHECK(page.subplotCount() == 0);
    CHECK(!page.restoreDockState(QByteArray()));

    // ADS 子管理器与工作台顶层管理器分属不同窗口层级
    CHECK(page.dockManager() != nullptr);
    CHECK(page.dockManager()->dockWidgetsMap().isEmpty());

    auto *d1 = page.addSubplot(QStringLiteral("c1"), QStringLiteral("Roll"));
    auto *d2 = page.addSubplot(QStringLiteral("c2"), QStringLiteral("Pitch"));
    CHECK(d1 != nullptr);
    CHECK(d2 != nullptr);
    CHECK(page.subplotCount() == 2);
    CHECK(page.dockManager()->dockWidgetsMap().size() == 2);
    // 同名 id 覆盖不增数
    page.addSubplot(QStringLiteral("c1"), QStringLiteral("Roll"));
    CHECK(page.subplotCount() == 2);

    QwtSubplotWidget *w1 = page.subplotById(QStringLiteral("c1"));
    QwtSubplotWidget *w2 = page.subplotById(QStringLiteral("c2"));
    CHECK(w1 != nullptr);
    CHECK(w2 != nullptr);
    const QVector<double> x = linspace(16, 0.0, 5.0);
    CHECK(w1->setSeries(QStringLiteral("roll"), x, x, SeriesStyle::Lines, QColor(Qt::red)));
    CHECK(w2->setSeries(QStringLiteral("pitch"), x, x, SeriesStyle::Lines, QColor(Qt::blue)));

    // link X：w1 的范围变化回写到 w2（信号路径直接触发，不依赖真实鼠标事件）
    page.setLinkX(true);
    w1->setXRange(1.0, 3.0);
    Q_EMIT w1->xRangeChanged(1.0, 3.0, w1);
    CHECK(w2->viewRect().left() == 1.0);
    CHECK(w2->viewRect().right() == 3.0);
    // link X 关闭后不再联动
    page.setLinkX(false);
    Q_EMIT w1->xRangeChanged(0.0, 9.0, w1);
    CHECK(w2->viewRect().right() == 3.0);
    page.setLinkX(true);

    // 跨 subplot 游标同步
    Q_EMIT w1->cursorMoved(2.5, w1);
    CHECK(page.cursorSync());
    page.setCursorSync(false);
    CHECK(!page.cursorSync());

    // 浮动拖拽 + ADS saveState/restoreState：保存浮动前的停靠态，浮动后再恢复应回到停靠态。
    page.show();
    QApplication::processEvents();
    const QByteArray state = page.saveDockState();
    CHECK(!state.isEmpty());
    d1->setFloating();
    CHECK(page.dockManager()->floatingWidgets().size() == 1);
    CHECK(page.restoreDockState(state));
    CHECK(page.dockManager()->dockWidgetsMap().size() == 2);
    // 恢复后两个 subplot 都回到停靠区（d1 在浮动前保存的态不含浮动容器）。
    CHECK(d1->dockAreaWidget() != nullptr);
    CHECK(d2->dockAreaWidget() != nullptr);

    // 拖放接收端：宿主注入 MIME 判定与落地，真实派发 QDragEnter/QDrop 事件。
    QMimeData mime;
    mime.setData(QStringLiteral("application/x-test"), QByteArray("c3"));
    auto acceptor = [](const QMimeData *m) { return m && m->hasFormat(QStringLiteral("application/x-test")); };

    // 路径一：空白页收到 drop → 新建 subplot
    int pageDrops = 0;
    {
        QwtSubplotPage empty;
        empty.setDropAcceptor(acceptor);
        empty.setDropHandler([&pageDrops](const QMimeData *, QwtSubplotPage *target) {
            ++pageDrops;
            target->addSubplot(QStringLiteral("c3"), QStringLiteral("New"));
        });
        CHECK(empty.subplotCount() == 0);
        QDragEnterEvent enter(QPoint(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(&empty, &enter);
        CHECK(enter.isAccepted());
        QDropEvent drop(QPoint(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(&empty, &drop);
        CHECK(drop.isAccepted());
        CHECK(pageDrops == 1);
        CHECK(empty.subplotCount() == 1);
    }

    // 路径二：已有 subplot 收到 drop → 叠加曲线
    int seriesDrops = 0;
    QwtSubplotPage::SubplotDropHandler subHandler = [&seriesDrops, w1](const QMimeData *, QwtSubplotWidget *target) {
        ++seriesDrops;
        CHECK(target == w1);
    };
    w1->setDropAcceptor(acceptor);
    w1->setDropHandler(subHandler);
    QDragEnterEvent subEnter(QPoint(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(w1, &subEnter);
    CHECK(subEnter.isAccepted());
    QDropEvent subDrop(QPoint(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(w1, &subDrop);
    CHECK(subDrop.isAccepted());
    CHECK(seriesDrops == 1);

    // 删除
    CHECK(page.removeSubplot(QStringLiteral("c2")));
    CHECK(page.subplotCount() == 1);
    CHECK(!page.removeSubplot(QStringLiteral("c2")));
    page.clearSubplots();
    CHECK(page.subplotCount() == 0);
    CHECK(page.dockManager()->dockWidgetsMap().isEmpty());
}

TEST_CASE("QwtSubplotToolbar: PJ4 hover 按钮、双击重命名、拆分/全屏/关闭与主题色")
{
    static char _arg0[] = "test";
    static char *_argv[] = {_arg0};
    int _argc = 1;
    QApplication app(_argc, _argv);
    QwtSubplotPage page;
    page.resize(900, 600);
    page.show();
    QApplication::processEvents();

    int titled = 0;
    int split = 0;
    int closed = 0;
    QString lastTitle;
    QObject::connect(&page, &QwtSubplotPage::subplotTitleChanged, [&](const QString &id, const QString &title) {
        CHECK(id == QStringLiteral("c1"));
        lastTitle = title;
        ++titled;
    });
    QObject::connect(&page, &QwtSubplotPage::subplotSplit, [&](const QString &src, const QString &next) {
        CHECK(src == QStringLiteral("c1"));
        CHECK(next == QStringLiteral("s1"));
        ++split;
    });
    QObject::connect(&page, &QwtSubplotPage::subplotCloseRequested, [&](const QString &id) {
        CHECK(id == QStringLiteral("c1"));
        ++closed;
    });
    page.setSubplotCreator([](const QString &) { return QStringLiteral("s1"); });

    auto *dock = page.addSubplot(QStringLiteral("c1"), QStringLiteral("姿态角"));
    REQUIRE(dock != nullptr);
    CHECK(dock->objectName() == QStringLiteral("c1")); // 稳定 id 作 ADS 持久化键
    auto *toolbar = dock->findChild<QwtSubplotToolbar *>();
    REQUIRE(toolbar != nullptr);
    CHECK(toolbar->title() == QStringLiteral("姿态角"));

    auto *label = toolbar->findChild<QLabel *>(QStringLiteral("qwtSubplotTitleLabel"));
    auto *rename = toolbar->findChild<QLineEdit *>(QStringLiteral("qwtSubplotRenameEdit"));
    auto *splitH = toolbar->findChild<QPushButton *>(QStringLiteral("qwtSubplotSplitH"));
    auto *splitV = toolbar->findChild<QPushButton *>(QStringLiteral("qwtSubplotSplitV"));
    auto *full = toolbar->findChild<QPushButton *>(QStringLiteral("qwtSubplotFullscreen"));
    auto *close = toolbar->findChild<QPushButton *>(QStringLiteral("qwtSubplotClose"));
    REQUIRE(label != nullptr);
    REQUIRE(rename != nullptr);
    REQUIRE(splitH != nullptr);
    REQUIRE(splitV != nullptr);
    REQUIRE(full != nullptr);
    REQUIRE(close != nullptr);

    // 初始只露关闭；鼠标进入悬浮栏后浮现拆分/全屏按钮，离开后收回。
    QEvent initLeave(QEvent::Leave);
    QApplication::sendEvent(toolbar, &initLeave);
    CHECK(!splitH->isVisible());
    CHECK(!splitV->isVisible());
    CHECK(!full->isVisible());
    CHECK(close->isVisible());
    QEnterEvent enter(QPointF(10, 10), QPointF(10, 10), QPointF(10, 10));
    QApplication::sendEvent(toolbar, &enter);
    CHECK(splitH->isVisible());
    CHECK(splitV->isVisible());
    CHECK(full->isVisible());
    QEvent leave(QEvent::Leave);
    QApplication::sendEvent(toolbar, &leave);
    CHECK(!splitH->isVisible());
    CHECK(!full->isVisible());

    // 双击标题进入内联重命名：Enter 提交，Esc 撤销。
    QMouseEvent dbl(QEvent::MouseButtonDblClick, QPointF(5, 5), QPointF(5, 5), QPointF(5, 5), Qt::LeftButton,
                    Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(label, &dbl);
    CHECK(rename->isVisible());
    rename->setText(QStringLiteral("滚转通道"));
    QKeyEvent ret(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
    QApplication::sendEvent(rename, &ret);
    CHECK(!rename->isVisible());
    CHECK(label->text() == QStringLiteral("滚转通道"));
    CHECK(dock->windowTitle() == QStringLiteral("滚转通道"));
    CHECK(lastTitle == QStringLiteral("滚转通道"));
    CHECK(titled == 1);

    QApplication::sendEvent(label, &dbl);
    rename->setText(QStringLiteral("不应提交"));
    QKeyEvent esc(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QApplication::sendEvent(rename, &esc);
    CHECK(label->text() == QStringLiteral("滚转通道"));
    CHECK(titled == 1);

    // 主题色下发到工具栏 QSS。
    toolbar->applyColors(QColor(0xff, 0xff, 0xff), QColor(0x22, 0x22, 0x22));
    CHECK(toolbar->styleSheet().contains(QStringLiteral("#ffffff")));
    CHECK(toolbar->styleSheet().contains(QStringLiteral("#222222")));

    // 图标由 SVG 渲染并按 applyColors 的 ink 着色：按钮图标非空、着色像素命中 ink，
    // 换色后旧 ink 消失。防止 SVG 资源路径/渲染失败时按钮退化成空白。
    const auto inkPixelCount = [](const QPushButton *btn, const QColor &expect) {
        const QImage img = btn->icon().pixmap(20, 20).toImage().convertToFormat(QImage::Format_ARGB32);
        int count = 0;
        for (int y = 0; y < img.height(); ++y)
            for (int x = 0; x < img.width(); ++x)
            {
                const QColor c = QColor::fromRgba(img.pixel(x, y));
                if (c.alpha() > 96 && qAbs(c.red() - expect.red()) < 16 && qAbs(c.green() - expect.green()) < 16 &&
                    qAbs(c.blue() - expect.blue()) < 16)
                    ++count;
            }
        return count;
    };
    CHECK(!splitH->icon().isNull());
    CHECK(!splitV->icon().isNull());
    CHECK(!full->icon().isNull());
    CHECK(!close->icon().isNull());
    CHECK(inkPixelCount(splitH, QColor(0x22, 0x22, 0x22)) > 0);
    CHECK(inkPixelCount(splitV, QColor(0x22, 0x22, 0x22)) > 0);
    CHECK(inkPixelCount(full, QColor(0x22, 0x22, 0x22)) > 0);
    CHECK(inkPixelCount(close, QColor(0x22, 0x22, 0x22)) > 0);
    toolbar->applyColors(QColor(0xff, 0xff, 0xff), QColor(0xcc, 0x33, 0x33));
    CHECK(inkPixelCount(close, QColor(0xcc, 0x33, 0x33)) > 0);
    CHECK(inkPixelCount(close, QColor(0x22, 0x22, 0x22)) == 0);
    toolbar->applyColors(QColor(0xff, 0xff, 0xff), QColor(0x22, 0x22, 0x22));

    // 左/右拆分：ADS 真拆出第二个 subplot，id 由宿主回调分配。
    splitH->click();
    CHECK(split == 1);
    CHECK(page.subplotCount() == 2);
    CHECK(page.subplotById(QStringLiteral("s1")) != nullptr);

    // 全屏：隐藏其它 subplot，工具栏只剩折叠按钮；再次点击恢复。
    full->click();
    CHECK(page.isFullscreen());
    CHECK(!close->isVisible());
    full->click();
    CHECK(!page.isFullscreen());
    CHECK(close->isVisible());

    // 关闭按钮触发页内移除并向宿主发信号。
    close->click();
    CHECK(closed == 1);
    CHECK(page.subplotById(QStringLiteral("c1")) == nullptr);
    CHECK(page.subplotCount() == 1);
    page.clearSubplots();
    CHECK(page.subplotCount() == 0);
}

TEST_CASE("QwtChartItem: 九类特殊图表在 Qwt 画布上落地且自绘参照系收起坐标轴")
{
    static char _arg0[] = "test";
    static char *_argv[] = {_arg0};
    int _argc = 1;
    QApplication app(_argc, _argv);

    struct KindExpect
    {
        const char *kind;
        bool chromeFree;
    };
    const KindExpect kinds[] = {
        {"bar", true},      {"histogram", true}, {"fft", true},       {"traj3d", true},
        {"map", true},      {"surface3d", true}, {"waterfall", true}, {"horizon", true},
        {"attitude", true}, {"compass", true},   {"gauge", true},
    };

    QwtSubplotWidget widget;
    widget.resize(480, 320);
    widget.applyColors(QColor(0x12, 0x16, 0x1c), QColor(0x4f, 0xc3, 0xff), QColor(0x30, 0x39, 0x46),
                       QColor(0xff, 0x00, 0x80));
    widget.show();
    QApplication::processEvents();

    const QVector<double> x = linspace(64, 0.0, 6.28);
    for (const KindExpect &k : kinds)
    {
        QwtChartSpec spec;
        spec.x = x;
        spec.y = linspace(64, -1.0, 1.0);
        spec.z = QVector<double>(x.size(), 0.5);
        spec.rows.append(spec.y);
        spec.rows.append(spec.y);
        spec.labels << QStringLiteral("C1") << QStringLiteral("C2");
        spec.scalarA = 0.3;
        spec.scalarB = 0.1;
        spec.scalarC = 1.0;
        spec.bins = 12;
        widget.setChart(QString::fromLatin1(k.kind), spec);
        CHECK(widget.chartType() == QString::fromLatin1(k.kind));
        CHECK(isSpecialChartType(QString::fromLatin1(k.kind)));
        // 特殊图表在画布内自绘参照系：Qwt 轴与网格必须收起，避免双重坐标重叠。
        CHECK(widget.gridVisible() == false);
        CHECK(widget.boxVisible() == false);
        // 真实绘制一遍：抓到除零/空序列/裁剪越界等绘制期回归。
        const QImage shot = widget.grab().toImage();
        CHECK(!shot.isNull());
        CHECK(shot.width() > 0);
    }

    // 切回普通曲线：特殊图表卸载，轴与网格恢复。
    widget.setChart(QString(), QwtChartSpec{});
    CHECK(widget.chartType().isEmpty());
    CHECK(widget.chartSpec() == nullptr);
    CHECK(widget.gridVisible() == true);
    CHECK(widget.boxVisible() == true);
    widget.hide();
}

TEST_CASE("QwtOverlayItem: 游标移动零重建，稳态置脏后重建一次")
{
    static char _arg0[] = "test";
    static char *_argv[] = {_arg0};
    int _argc = 1;
    QApplication app(_argc, _argv);

    QwtSubplotWidget widget;
    widget.resize(560, 360);
    widget.show();
    QApplication::processEvents();
    const QVector<double> x = linspace(100, 0.0, 10.0);
    const QVector<double> y = linspace(100, -1.0, 1.0);
    CHECK(widget.setSeries(QStringLiteral("a"), x, y, SeriesStyle::Lines, QColor(0x4f, 0xc3, 0xff)));
    widget.autoScale();

    // 首帧把稳态缓存建起来，然后清零计数。
    widget.setBookmarks({2.0, 5.0});
    widget.setABMarkers(1.0, 4.0, true);
    (void)widget.grab();
    widget.resetOverlayCacheStats();
    CHECK(widget.overlayCacheRebuilds() == 0);

    // 契约不变量：游标组（同步游标）每帧实时画，不进稳态缓存 → 20 次移动零重建。
    for (int i = 0; i < 20; ++i)
    {
        widget.setSyncCursor(1.0 + i * 0.1, true);
        (void)widget.grab();
    }
    CHECK(widget.overlayCacheRebuilds() == 0);

    // 稳态层置脏 → 下一帧合成独占重建 1 次。
    widget.setBookmarks({3.0});
    (void)widget.grab();
    CHECK(widget.overlayCacheRebuilds() == 1);
    // A/B 置脏同理。
    widget.setABMarkers(2.0, 6.0, false);
    (void)widget.grab();
    CHECK(widget.overlayCacheRebuilds() == 2);
    // 视口变化级联重建（签名变化）。
    widget.setXRange(1.0, 8.0);
    (void)widget.grab();
    CHECK(widget.overlayCacheRebuilds() == 3);
    widget.hide();
}
