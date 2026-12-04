// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "itemsearch.h"

#include <QQuickItem>
#include <QQuickWindow>

namespace QuickUiTest {

namespace {

void collectNamed(QQuickItem *item, const QString &objectName, QList<QQuickItem *> &found)
{
    const QList<QQuickItem *> children = item->childItems();
    for (QQuickItem *child : children) {
        if (child->objectName() == objectName)
            found.append(child);
        collectNamed(child, objectName, found);
    }
}

} // namespace

QQuickItem *visualRootOf(QObject *root)
{
    if (auto *window = qobject_cast<QQuickWindow *>(root))
        return window->contentItem();
    return qobject_cast<QQuickItem *>(root);
}

QList<QQuickItem *> itemsNamed(QQuickItem *root, const QString &objectName)
{
    QList<QQuickItem *> found;
    if (root)
        collectNamed(root, objectName, found);
    return found;
}

QQuickItem *firstShowing(const QList<QQuickItem *> &items)
{
    // isVisible() is the effective visibility: the item's own and every
    // ancestor's.
    for (QQuickItem *item : items) {
        if (item->isVisible())
            return item;
    }
    return items.isEmpty() ? nullptr : items.first();
}

} // namespace QuickUiTest
