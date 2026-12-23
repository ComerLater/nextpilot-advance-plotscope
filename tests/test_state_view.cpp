// 状态视图验收（Qwt 侧）：
//   1) FNV-1a 64 位哈希标准向量（公开算法测试向量）；
//   2) stateColorIndex golden —— 与 PJ4 pj_widgets/tests/state_colors_test.cpp 的断言值逐一相同；
//   3) Okabe-Ito 调色板 RGB 与 PJ4 kStatePalette 一致（抽查首尾 + 中段）；
//   4) QwtSubplotWidget::setStateBands —— 行计数、渲染不崩、带子确实画进图像（稳态叠加层
//      LayerStateBand）、清空后复原。
//
// 不引入 QtTest —— 与 test_qwt_subplot.cpp 同款 CHECK 硬断言（Release 兼容）。
#include <QwtSubplotWidget.h>

#include "StateColors.h"

#include <QApplication>
#include <QColor>
#include <QHash>
#include <QImage>

#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "doctest_compat.h"

using namespace nextpilot::plotscope::qwtplot;

TEST_CASE("test state view")
{
    static char _arg0[] = "test";
    static char *_argv[] = {_arg0};
    int _argc = 1;
    QApplication app(_argc, _argv);

    // ---- 1) FNV-1a 64 位标准向量 ----
    CHECK(fnv1a64("") == 0xcbf29ce484222325ULL);       // 空串 = offset basis
    CHECK(fnv1a64("a") == 0xaf63dc4c8601ec8cULL);      // 公开测试向量
    CHECK(fnv1a64("foobar") == 0x85944171f73967e8ULL); // 公开测试向量

    // ---- 2) stateColorIndex golden（与 PJ4 state_colors_test.cpp 一致）----
    static_assert(kStatePalette.size() == 10, "palette size must match PJ4");
    static_assert(stateColorIndex("") == 7, "empty label hashes to grey");
    static_assert(stateColorIndex("True") == 7);
    static_assert(stateColorIndex("False") == 4);
    static_assert(stateColorIndex("RUNNING") == 0);
    CHECK(stateColorIndex("true") != stateColorIndex("false"));
    // 稳定性：同一标签跨调用一致（constexpr 保证，这里是防御性确认）。
    CHECK(stateColorIndex("ARMED") == stateColorIndex("ARMED"));
    // 离散分布：8 个互异标签应命中 >=3 个桶（10 桶允许碰撞，但不应全挤一桶）。
    bool seen[10] = {};
    for (const char *s : {"0", "1", "2", "3", "4", "5", "6", "7"})
        seen[stateColorIndex(s)] = true;
    int buckets = 0;
    for (bool b : seen)
        buckets += b;
    CHECK(buckets >= 3);

    // ---- 3) 调色板 RGB 抽查----
    {
        const QColor c = stateColor(QStringLiteral("RUNNING"));
        CHECK(c.red() == 0x00 && c.green() == 0x72 && c.blue() == 0xB2); // blue（索引 0）
        const QColor g = stateColor(QString());                          // 索引 7 = grey
        CHECK(g.red() == 0x99 && g.green() == 0x99 && g.blue() == 0x99);
        const QColor f = stateColor(QStringLiteral("False")); // 索引 4 = sky blue
        CHECK(f.red() == 0x56 && f.green() == 0xB4 && f.blue() == 0xE9);
    }

    // ---- 4) QwtSubplotWidget::setStateBands ----
    {
        QwtSubplotWidget subplot;
        subplot.resize(640, 480);
        const QColor bg(0x10, 0x16, 0x1c);
        subplot.applyColors(bg, QColor(0x4f, 0xc3, 0xff), QColor(0x30, 0x39, 0x46), QColor(0xff, 0x00, 0x80));
        subplot.setXRange(0.0, 10.0);
        subplot.setYRange(-1.0, 1.0);
        CHECK(subplot.stateRowCount() == 0);

        // 三态通道：flight_mode 0/1/2 各占一段时间。
        StateRowMark row;
        row.channel = QStringLiteral("vehicle.status.flight_mode");
        const auto seg = [](double t0, double t1, const char *label) {
            StateBandMark s;
            s.tStart = t0;
            s.tEnd = t1;
            s.label = QString::fromUtf8(label);
            return s;
        };
        row.segments << seg(0.0, 2.5, "0") << seg(2.5, 6.0, "1") << seg(6.0, 10.0, "2");
        QVector<StateRowMark> rows;
        rows << row;
        subplot.setStateBands(rows);
        CHECK(subplot.stateRowCount() == 1);

        subplot.show();
        QApplication::processEvents();

        // 渲染不崩且确实画了东西：段是 0.82 alpha 的调色板色叠在画布背景上，
        // 匹配"合成后的期望色"（0.82*pal + 0.18*bg）而非原色。
        const QImage img = subplot.grab().toImage();
        CHECK(!img.isNull());
        // 画布实际底色以图像中出现最多的颜色为准（Qwt 画布背景由 subplot palette 决定，
        // 不假定与 applyColors 的入参一致），再按 0.82 叠加公式验证色带。
        QHash<QRgb, int> histogram;
        for (int y = 0; y < img.height(); y += 4)
            for (int x = 0; x < img.width(); x += 4)
                ++histogram[img.pixel(x, y)];
        QRgb dominant = 0;
        int dominantCount = -1;
        for (auto it = histogram.constBegin(); it != histogram.constEnd(); ++it)
            if (it.value() > dominantCount)
            {
                dominant = it.key();
                dominantCount = it.value();
            }
        const QColor plotBg = QColor::fromRgb(dominant);
        bool foundPalette = false;
        for (const QColor &pal :
             {stateColor(QStringLiteral("0")), stateColor(QStringLiteral("1")), stateColor(QStringLiteral("2"))})
        {
            const int er = qRound(0.82 * pal.red() + 0.18 * plotBg.red());
            const int eg = qRound(0.82 * pal.green() + 0.18 * plotBg.green());
            const int eb = qRound(0.82 * pal.blue() + 0.18 * plotBg.blue());
            for (int y = 0; y < img.height() && !foundPalette; ++y)
                for (int x = 0; x < img.width(); ++x)
                {
                    const QColor px = img.pixelColor(x, y);
                    if (qAbs(px.red() - er) <= 3 && qAbs(px.green() - eg) <= 3 && qAbs(px.blue() - eb) <= 3)
                    {
                        foundPalette = true;
                        break;
                    }
                }
        }
        CHECK(foundPalette); // 至少一段以调色板合成色出现

        // 两行也工作；清空复原。
        StateRowMark row2;
        row2.channel = QStringLiteral("vehicle.status.armed");
        row2.segments << seg(0.0, 5.0, "true") << seg(5.0, 10.0, "false");
        rows << row2;
        subplot.setStateBands(rows);
        CHECK(subplot.stateRowCount() == 2);
        CHECK(!subplot.grab().isNull()); // 两行渲染不崩
        subplot.clearStateBands();
        CHECK(subplot.stateRowCount() == 0);
        CHECK(!subplot.grab().isNull()); // 清空后渲染不崩
        subplot.hide();
    }

    fprintf(stderr, "[OK] state view golden: FNV-1a vectors + PJ4 palette/index + Qwt state bands\n");
}
