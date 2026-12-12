#include "ScintillaMinimap.h"

#include "ScintillaEditorWidget.h"

#include "Scintilla.h"

#include <QPainter>
#include <QMouseEvent>
#include <QColor>
#include <QEnterEvent>

#include <cstddef>

namespace nextpilot::plotscope::scintillaeditor {

namespace {

// Scintilla 颜色是 0x00RRGGBB（本仓 colorToScintilla 用 (r<<16)|(g<<8)|b）。
QColor fromScintilla(unsigned int c)
{
    return QColor(static_cast<int>((c >> 16) & 0xFF), static_cast<int>((c >> 8) & 0xFF), static_cast<int>(c & 0xFF));
}

// minimap 固定几何：每字符约 1px 宽、每行约 2px 高（对位 VSCode 缩略密度）。
constexpr int kCharW = 1;
constexpr int kLineH = 2;

QColor fallbackBackground() { return QColor(QStringLiteral("#1E1E1E")); }

} // namespace

ScintillaMinimap::ScintillaMinimap(ScintillaEditorWidget *editor, QWidget *parent) : QWidget(parent), m_editor(editor)
{
    setObjectName(QStringLiteral("editor.scintilla.minimap"));
    setAttribute(Qt::WA_OpaquePaintEvent, true);
    setCursor(Qt::PointingHandCursor);
    setToolTip(QStringLiteral("Minimap — 点击/拖动跳转到对应行"));
    // P0-2：modified/verticalScrolled 逐键触发，合并到每帧一次重绘，避免大日志卡输入。
    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(16); // ~60fps，与 VSCode 的 rAF 节流同量级。
    connect(&m_refreshTimer, &QTimer::timeout, this, [this]() { QWidget::update(); });
    refreshStyleColors();
}

QSize ScintillaMinimap::sizeHint() const { return QSize(96, 0); }

void ScintillaMinimap::setRenderCharacters(bool on)
{
    if (m_renderCharacters == on)
        return;
    m_renderCharacters = on;
    QWidget::update();
}

void ScintillaMinimap::setShowSliderMouseOver(bool mouseOver)
{
    if (m_sliderMouseOver == mouseOver)
        return;
    m_sliderMouseOver = mouseOver;
    QWidget::update();
}

void ScintillaMinimap::setMaxColumn(int maxColumn)
{
    if (m_maxColumn == maxColumn)
        return;
    m_maxColumn = maxColumn;
    QWidget::update();
}

void ScintillaMinimap::scheduleRefresh()
{
    if (!m_refreshTimer.isActive())
        m_refreshTimer.start();
}

void ScintillaMinimap::invalidateStyleColors()
{
    m_styleColorsDirty = true;
    scheduleRefresh();
}

void ScintillaMinimap::refreshStyleColors()
{
    // SCI_STYLEGETFORE/BACK 经返回值返回 0x00RRGGBB，不经指针参数。
    // 只在主题切换（invalidateStyleColors）时重建，避免每次绘制 512 次同步 IPC。
    for (int i = 0; i < 256; ++i)
    {
        m_foreColors[i] = static_cast<unsigned int>(m_editor->send(SCI_STYLEGETFORE, static_cast<uptr_t>(i)));
        m_backColors[i] = static_cast<unsigned int>(m_editor->send(SCI_STYLEGETBACK, static_cast<uptr_t>(i)));
    }
    // minimap 底色取 STYLE_DEFAULT 的 BACK（= editor.background），不取 FORE。
    m_background = static_cast<unsigned int>(m_editor->send(SCI_STYLEGETBACK, static_cast<uptr_t>(STYLE_DEFAULT)));
    m_styleColorsDirty = false;
}

int ScintillaMinimap::layoutMetrics(int *docHeight, int *viewportHeight, int *firstVisible) const
{
    const int lines = static_cast<int>(m_editor->send(SCI_GETLINECOUNT));
    const int lineCount = lines > 0 ? lines : 1;
    const int total = lineCount * kLineH;
    const int first = static_cast<int>(m_editor->send(SCI_GETFIRSTVISIBLELINE));
    const int visible = static_cast<int>(m_editor->send(SCI_LINESONSCREEN));
    if (docHeight)
        *docHeight = total;
    if (viewportHeight)
        *viewportHeight = visible * kLineH;
    if (firstVisible)
        *firstVisible = first;
    // 文档比 widget 高时压缩到 widget 高度，保证整篇可见（VSCode minimap 语义）。
    // scale 下限钳到 1，避免极端行数（>1000×height）时整除为 0 导致全部行画到 y=0。
    return total > height() && total > 0 ? qMax(1, qMin(1000, height() * 1000 / total)) : 1000;
}

void ScintillaMinimap::paintEvent(QPaintEvent *)
{
    if (m_styleColorsDirty)
        refreshStyleColors();
    QPainter p(this);
    const QColor bg = fromScintilla(m_background);
    p.fillRect(rect(), bg.isValid() && bg.alpha() > 0 ? bg : fallbackBackground());

    int docHeight = 0;
    int viewportHeight = 0;
    int firstVisible = 0;
    const int scale = layoutMetrics(&docHeight, &viewportHeight, &firstVisible); // 千分数
    const int lines = static_cast<int>(m_editor->send(SCI_GETLINECOUNT));
    const int maxChars = qMax(1, m_maxColumn);

    int lastEnd = 0;
    for (int line = 0; line < lines; ++line)
    {
        const int y = line * kLineH * scale / 1000;
        if (y >= height())
            break;
        const sptr_t start = line == 0 ? 0 : lastEnd;
        const sptr_t end = m_editor->send(SCI_GETLINEENDPOSITION, static_cast<uptr_t>(line));
        lastEnd = static_cast<int>(end);
        const int len = static_cast<int>(end - start);
        if (len <= 0)
            continue;

        if (!m_renderCharacters)
        {
            // 纯色块模式：取该行首字符 style 颜色画满一整行宽。
            const int style = static_cast<int>(m_editor->send(SCI_GETSTYLEAT, static_cast<uptr_t>(start)));
            const QColor c = fromScintilla(m_foreColors[style & 0xFF]);
            p.fillRect(0, y, width(), kLineH, c.isValid() && c.alpha() > 0 ? c : bg);
            continue;
        }

        // 逐字符模式：SCI_GETSTYLEDTEXT 一次取 (char, style) 交错缓冲，避免逐字节 send。
        const int n = qMin(len, maxChars);
        QByteArray buffer(static_cast<qsizetype>(n) * 2, '\0');
        Sci_TextRange range{};
        range.chrg.cpMin = static_cast<Sci_PositionCR>(start);
        range.chrg.cpMax = static_cast<Sci_PositionCR>(start + n);
        range.lpstrText = buffer.data();
        m_editor->send(SCI_GETSTYLEDTEXT, 0, reinterpret_cast<sptr_t>(&range));
        const char *data = buffer.constData();
        for (int col = 0; col < n; ++col)
        {
            // P0-tidy：显式扩宽到 ptrdiff_t，消除 int 相乘后隐式扩宽的 finding。
            const std::ptrdiff_t offset = static_cast<std::ptrdiff_t>(col) * 2;
            const char ch = data[offset];
            if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n')
                continue;
            const int style = static_cast<unsigned char>(data[offset + 1]);
            const QColor c = fromScintilla(m_foreColors[style & 0xFF]);
            p.fillRect(col * kCharW, y, kCharW, kLineH, c.isValid() && c.alpha() > 0 ? c : bg);
        }
    }

    // 视口框（对位 VSCode minimap slider）：mouseover 模式仅悬停时显示。
    const bool showSlider = !m_sliderMouseOver || m_hovered;
    if (showSlider)
    {
        const int vy = firstVisible * kLineH * scale / 1000;
        const int vh = qMax(2, viewportHeight * scale / 1000);
        // 蒙层明暗按背景色判定（不是前景色），亮/暗主题都可辨。
        const int gray = bg.isValid() ? (bg.red() + bg.green() + bg.blue()) / 3 : 32;
        const QColor overlay = gray > 128 ? QColor(0, 0, 0, 40) : QColor(255, 255, 255, 48);
        p.fillRect(0, 0, width(), vy, overlay);
        p.fillRect(0, vy + vh, width(), height() - vy - vh, overlay);
        p.setPen(gray > 128 ? QColor(0, 0, 0, 90) : QColor(255, 255, 255, 110));
        p.drawRect(0, vy, width() - 1, vh);
    }
}

void ScintillaMinimap::scrollToY(int y)
{
    int docHeight = 0;
    int viewportHeight = 0;
    int firstVisible = 0;
    const int scale = layoutMetrics(&docHeight, &viewportHeight, &firstVisible);
    const int docY = scale > 0 ? y * 1000 / scale : y;
    const int line = docY / kLineH;
    const int lines = static_cast<int>(m_editor->send(SCI_GETLINECOUNT));
    // 对位 VSCode minimap 点击：命中行落在可视区中部（revealLineInCenter），非置顶。
    const int visible = qMax(1, static_cast<int>(m_editor->send(SCI_LINESONSCREEN)));
    const int target = qBound(0, line - visible / 2, qMax(0, lines - 1));
    m_editor->send(SCI_SETFIRSTVISIBLELINE, static_cast<uptr_t>(target));
}

void ScintillaMinimap::mousePressEvent(QMouseEvent *event) { scrollToY(event->pos().y()); }

void ScintillaMinimap::mouseMoveEvent(QMouseEvent *event)
{
    if (event->buttons() & Qt::LeftButton)
        scrollToY(event->pos().y());
}

void ScintillaMinimap::enterEvent(QEnterEvent *)
{
    if (m_sliderMouseOver && !m_hovered)
    {
        m_hovered = true;
        QWidget::update();
    }
}

void ScintillaMinimap::leaveEvent(QEvent *)
{
    if (m_hovered)
    {
        m_hovered = false;
        QWidget::update();
    }
}

} // namespace nextpilot::plotscope::scintillaeditor
