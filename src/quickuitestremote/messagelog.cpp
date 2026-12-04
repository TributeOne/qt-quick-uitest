// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "messagelog.h"

#include <QJsonObject>
#include <QMutex>
#include <QString>

#include <cstring>

namespace QuickUiTest::Remote {

namespace {

constexpr qsizetype keptAtMost = 500;

// Messages come from any thread.
Q_CONSTINIT QBasicMutex mutex;
QJsonArray *kept = nullptr;
QtMessageHandler previous = nullptr;

void keep(QtMsgType type, const QMessageLogContext &context, const QString &message)
{
    if (type == QtWarningMsg || type == QtCriticalMsg) {
        QJsonObject entry;
        entry.insert(QStringLiteral("type"),
                     type == QtWarningMsg ? QStringLiteral("warning") : QStringLiteral("critical"));
        entry.insert(QStringLiteral("message"), message);
        if (context.category && std::strcmp(context.category, "default") != 0)
            entry.insert(QStringLiteral("category"), QString::fromUtf8(context.category));
        if (context.file) {
            entry.insert(QStringLiteral("file"), QString::fromUtf8(context.file));
            entry.insert(QStringLiteral("line"), context.line);
        }
        const QMutexLocker locker(&mutex);
        if (kept->size() >= keptAtMost)
            kept->removeFirst();
        kept->append(entry);
    }
    if (previous)
        previous(type, context, message);
}

} // namespace

void keepMessages()
{
    {
        const QMutexLocker locker(&mutex);
        if (kept)
            return;
        kept = new QJsonArray;
    }
    previous = qInstallMessageHandler(keep);
}

QJsonArray takeMessages()
{
    const QMutexLocker locker(&mutex);
    if (!kept)
        return {};
    QJsonArray taken;
    taken.swap(*kept);
    return taken;
}

} // namespace QuickUiTest::Remote
