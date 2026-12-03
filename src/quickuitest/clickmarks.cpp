// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "clickmarks.h"

#include <QColor>
#include <QPainter>
#include <QPen>

namespace QuickUiTest {

namespace {

// The mark's measures in device-independent units.
constexpr qreal armStart = 5;
constexpr qreal armEnd = 20;
constexpr qreal ringRadius = 11;
constexpr qreal lineWidth = 3;
constexpr qreal outlineWidth = 8;

void strokeMark(QPainter &painter, const ClickMark &mark, const QColor &color, qreal width)
{
    painter.setPen(QPen(color, width, Qt::SolidLine, Qt::RoundCap));
    painter.setBrush(Qt::NoBrush);
    painter.drawLines(mark.arms);
    painter.drawEllipse(mark.center, mark.ringRadius, mark.ringRadius);
}

} // namespace

ClickMark clickMarkAt(const QPointF &point, qreal scale)
{
    ClickMark mark;
    mark.center = point * scale;
    for (const QPointF &direction :
         { QPointF(1, 0), QPointF(-1, 0), QPointF(0, 1), QPointF(0, -1) }) {
        mark.arms.append(QLineF(mark.center + direction * armStart * scale,
                                mark.center + direction * armEnd * scale));
    }
    mark.ringRadius = ringRadius * scale;
    mark.lineWidth = lineWidth * scale;
    mark.outlineWidth = outlineWidth * scale;
    return mark;
}

void paintClickMarks(QImage &image, const QList<QPointF> &points, qreal scale)
{
    if (points.isEmpty() || image.isNull())
        return;
    // The geometry is in pixels already: the painter must not scale it a
    // second time by the image's own device pixel ratio.
    const qreal ratio = image.devicePixelRatio();
    image.setDevicePixelRatio(1);
    {
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing);
        for (const QPointF &point : points) {
            const ClickMark mark = clickMarkAt(point, scale);
            strokeMark(painter, mark, QColor(255, 255, 255), mark.outlineWidth);
            strokeMark(painter, mark, QColor(225, 0, 30), mark.lineWidth);
        }
    }
    image.setDevicePixelRatio(ratio);
}

} // namespace QuickUiTest
