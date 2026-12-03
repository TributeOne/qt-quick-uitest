// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

// What the runner's tests read back from a run folder: the QML singleton
// RunProbe of the module QuickUiTestTests.

#pragma once

#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QtQml/qqmlregistration.h>

#include <memory>
#include <vector>

class RunProbe : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    using QObject::QObject;

    // A folder that does not exist yet, inside a temporary folder removed
    // with the probe.
    Q_INVOKABLE QString newRunFolder()
    {
        m_folders.push_back(std::make_unique<QTemporaryDir>());
        return m_folders.back()->path() + QStringLiteral("/run");
    }

    // Hands object to C++ ownership: QML's destroy() then refuses it, as
    // it refuses every object QML did not create dynamically.
    Q_INVOKABLE void ownByCpp(QObject *object) const
    {
        QQmlEngine::setObjectOwnership(object, QQmlEngine::CppOwnership);
    }

    // Deletes an object handed to ownByCpp().
    Q_INVOKABLE void deleteLater(QObject *object) const
    {
        if (object)
            object->deleteLater();
    }

    Q_INVOKABLE bool exists(const QString &path) const { return QFileInfo::exists(path); }

    // The file's text; empty when it cannot be read.
    Q_INVOKABLE QString read(const QString &path) const
    {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly))
            return QString();
        return QString::fromUtf8(file.readAll());
    }

    // The names of the PNG files in a folder, sorted.
    Q_INVOKABLE QStringList pictures(const QString &folder) const
    {
        return QDir(folder).entryList({ QStringLiteral("*.png") }, QDir::Files, QDir::Name);
    }

    // Puts a folder where the file path would be (removing a file there),
    // so nothing can be written as that file. False when that failed.
    Q_INVOKABLE bool blockFile(const QString &path) const
    {
        if (QFileInfo(path).isFile() && !QFile::remove(path))
            return false;
        return QDir().mkpath(path);
    }

    Q_INVOKABLE int imageWidth(const QString &path) const { return QImage(path).width(); }
    Q_INVOKABLE int imageHeight(const QString &path) const { return QImage(path).height(); }

    // Whether the pixel at (x, y) of the image is the click mark's red.
    Q_INVOKABLE bool isMarkRed(const QString &path, int x, int y) const
    {
        const QImage image(path);
        if (!image.valid(x, y))
            return false;
        const QColor color = image.pixelColor(x, y);
        return color.red() > 180 && color.green() < 80 && color.blue() < 80;
    }

private:
    std::vector<std::unique_ptr<QTemporaryDir>> m_folders;
};
