// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "runfiles.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

namespace QuickUiTest {

QString runFilePath(const QString &directory, const QString &name)
{
    if (directory.isEmpty() || name.isEmpty() || name.startsWith(QLatin1Char('.'))
        || name.contains(QLatin1Char('/')) || name.contains(QLatin1Char('\\'))) {
        return QString();
    }
    return QDir(directory).filePath(name);
}

QString readRunFile(const QString &directory, const QString &name)
{
    const QString path = runFilePath(directory, name);
    if (path.isEmpty())
        return QString();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return QString();
    return QString::fromUtf8(file.read(runFileReadLimit)).trimmed();
}

bool writeRunFile(const QString &directory, const QString &name, const QString &text)
{
    const QString path = runFilePath(directory, name);
    if (path.isEmpty())
        return false;
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    const QByteArray bytes = text.toUtf8();
    return file.write(bytes) == bytes.size();
}

bool removeRunFile(const QString &directory, const QString &name)
{
    const QString path = runFilePath(directory, name);
    if (path.isEmpty())
        return false;
    return !QFileInfo::exists(path) || QFile::remove(path);
}

RunPlaces runPlacesUnder(const QString &dataDir, const QString &runId)
{
    if (dataDir.isEmpty())
        return RunPlaces{};
    const QDir base(QDir::cleanPath(dataDir));
    return RunPlaces{
        base.filePath(QStringLiteral("test-profile")),
        runFilePath(base.filePath(QStringLiteral("integration-runs")), runId),
    };
}

QString digitsOfAnswer(const QString &text, int count)
{
    QString digits;
    for (const QChar character : text) {
        if (character.isSpace())
            continue;
        if (character < QLatin1Char('0') || character > QLatin1Char('9'))
            return QString();
        digits.append(character);
    }
    return digits.size() == count ? digits : QString();
}

} // namespace QuickUiTest
