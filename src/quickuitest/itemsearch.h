// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

// Finding the items of an app by their objectName, as a scenario and a
// remote controller both do.

#pragma once

#include <QList>
#include <QString>

class QObject;
class QQuickItem;

namespace QuickUiTest {

// The item root stands for: a window's root item, or root itself when it
// is an item. Null for anything else.
QQuickItem *visualRootOf(QObject *root);

// Every item named objectName in the visual tree under root, in drawing
// order; root itself is not among them.
QList<QQuickItem *> itemsNamed(QQuickItem *root, const QString &objectName);

// The one of items that is meant: the first that shows (visible itself and
// through every ancestor), else the first; null for an empty list. A name
// can stand on a page hidden under another one and on the page on top.
QQuickItem *firstShowing(const QList<QQuickItem *> &items);

} // namespace QuickUiTest
