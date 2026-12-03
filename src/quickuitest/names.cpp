// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "names.h"

#include <QRegularExpression>

namespace QuickUiTest {

QString screenshotNamePart(const QString &name)
{
    static const QRegularExpression notNameChars(QStringLiteral("[^a-z0-9]+"));
    static const QRegularExpression edgeDashes(QStringLiteral("^-+|-+$"));
    QString reduced = name.toLower();
    reduced.replace(notNameChars, QStringLiteral("-"));
    reduced.remove(edgeDashes);
    return reduced.isEmpty() ? QStringLiteral("x") : reduced;
}

QString screenshotFileName(int index, const QString &scenario, const QString &step)
{
    return QStringLiteral("%1-%2-%3.png")
            .arg(index, 2, 10, QLatin1Char('0'))
            .arg(screenshotNamePart(scenario), screenshotNamePart(step));
}

} // namespace QuickUiTest
