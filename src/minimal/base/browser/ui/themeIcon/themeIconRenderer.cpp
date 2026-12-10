#include "base/browser/ui/themeIcon/themeIconRenderer.h"

#include <QFile>
#include <QImage>
#include <QPainter>

namespace nextpilot::plotscope::base {

QIcon renderThemeIcon(const ThemeIcon &icon, const QColor &color)
{
    if (icon.id.isEmpty())
        return QIcon();
    const QString path = QStringLiteral(":/icons/%1.svg").arg(icon.id);
    if (!QFile::exists(path))
        return QIcon();

    const QIcon source(path);
    if (source.isNull())
        return QIcon();
    if (!color.isValid())
        return source;

    QIcon rendered;
    for (const int size : {16, 20, 24, 32})
    {
        QImage image = source.pixmap(size, size).toImage().convertToFormat(QImage::Format_ARGB32_Premultiplied);
        if (image.isNull())
            continue;
        QPainter painter(&image);
        // SourceIn：保留原始 alpha（含抗锯齿边缘），RGB 整体替换成目标色。
        painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
        painter.fillRect(image.rect(), color);
        painter.end();
        rendered.addPixmap(QPixmap::fromImage(image));
    }
    return rendered;
}

} // namespace nextpilot::plotscope::base
