// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

// The mark of a click on a step's picture: a red cross with a white
// outline and a small ring around the click point. Painted onto the saved
// image only, never into the app's scene.

#pragma once

#include <QImage>
#include <QLineF>
#include <QList>
#include <QPointF>

namespace QuickUiTest {

// The geometry of one mark in image pixels.
struct ClickMark
{
    // The click point.
    QPointF center;
    // The cross: four arms that leave a gap around the center, so the
    // clicked pixel itself stays visible.
    QList<QLineF> arms;
    // The ring's radius around the center.
    qreal ringRadius = 0;
    // The width of the red lines, and of the white lines under them.
    qreal lineWidth = 0;
    qreal outlineWidth = 0;
};

// The mark of a click at point, in the window's device-independent
// coordinates, on an image of scale pixels per such unit (the window's
// device pixel ratio). The mark has the same size in points on every
// screen.
ClickMark clickMarkAt(const QPointF &point, qreal scale);

// Paints the marks of points (as in clickMarkAt) onto image. Points
// outside the image are painted as far as they reach into it.
void paintClickMarks(QImage &image, const QList<QPointF> &points, qreal scale);

} // namespace QuickUiTest
