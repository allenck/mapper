#ifndef SVGICONENGINE_H
#define SVGICONENGINE_H
#include <QIcon>
#include <QByteArray>
#include <QSize>
#include <QPixmap>
#include <QPainter>
#include <QSvgRenderer>
#include <Qt>

QIcon createIconFromSvg(const QByteArray &svgData, const QSize &size = QSize(64, 64)) {
    // Validate input
    if (svgData.isEmpty() || size.isEmpty()) {
        return QIcon(); // Return empty icon if invalid
    }

    // Create SVG renderer from memory
    QSvgRenderer renderer(svgData);
    if (!renderer.isValid()) {
        return QIcon(); // Return empty icon if SVG is invalid
    }

    // Prepare transparent pixmap
    QPixmap pixmap(size);
    pixmap.fill(Qt::transparent);

    // Render SVG into pixmap
    QPainter painter(&pixmap);
    renderer.render(&painter);
    painter.end(); // Explicitly end painting

    return QIcon(pixmap);
}
#endif // SVGICONENGINE_H
