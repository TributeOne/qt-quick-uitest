// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "steplog.h"

#include <QFile>
#include <QSaveFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTimeZone>

namespace QuickUiTest {

namespace {

// text as a JSON string with its quotes. QJsonObject would sort the keys;
// the protocol keeps its own order, so the lines are put together here and
// only the escaping is Qt's.
QString jsonString(const QString &text)
{
    const QByteArray array = QJsonDocument(QJsonArray{ text }).toJson(QJsonDocument::Compact);
    // ["..."] without the brackets.
    return QString::fromUtf8(array.mid(1, array.size() - 2));
}

bool writeWhole(const QString &path, const QString &text, QIODevice::OpenMode mode)
{
    QFile file(path);
    if (!file.open(mode))
        return false;
    const QByteArray bytes = text.toUtf8();
    if (file.write(bytes) != bytes.size())
        return false;
    return file.flush();
}

} // namespace

QString statusWord(StepStatus status)
{
    switch (status) {
    case StepStatus::Ok:
        return QStringLiteral("ok");
    case StepStatus::Failed:
        return QStringLiteral("failed");
    case StepStatus::Skipped:
        return QStringLiteral("skipped");
    }
    return QString();
}

std::optional<StepStatus> statusOf(const QString &word)
{
    for (const StepStatus status : { StepStatus::Ok, StepStatus::Failed, StepStatus::Skipped }) {
        if (statusWord(status) == word)
            return status;
    }
    return std::nullopt;
}

QString resultWord(RunResult result)
{
    switch (result) {
    case RunResult::Passed:
        return QStringLiteral("passed");
    case RunResult::Failed:
        return QStringLiteral("failed");
    case RunResult::NotReady:
        return QStringLiteral("not-ready");
    }
    return QString();
}

QString stepLine(const StepRecord &record)
{
    return QStringLiteral("{\"index\":%1,\"scenario\":%2,\"step\":%3,\"status\":%4,\"note\":%5,"
                          "\"screenshot\":%6,\"ms\":%7}")
            .arg(QString::number(record.index), jsonString(record.scenario),
                 jsonString(record.step), jsonString(statusWord(record.status)),
                 jsonString(record.note),
                 record.screenshot.isNull() ? QStringLiteral("null")
                                            : jsonString(record.screenshot),
                 QString::number(record.ms));
}

RunResult resultOf(const QList<StepRecord> &records, bool notReady)
{
    if (notReady)
        return RunResult::NotReady;
    for (const StepRecord &record : records) {
        if (record.status == StepStatus::Failed)
            return RunResult::Failed;
    }
    return RunResult::Passed;
}

RunSummary RunSummary::of(const QList<StepRecord> &records, const QString &runId,
                          const QString &target, RunResult result, qint64 ms,
                          const QDateTime &startedAt)
{
    RunSummary summary;
    summary.runId = runId;
    summary.target = target;
    summary.result = result;
    summary.steps = int(records.size());
    for (const StepRecord &record : records) {
        if (record.status == StepStatus::Failed)
            ++summary.failed;
        else if (record.status == StepStatus::Skipped)
            ++summary.skipped;
    }
    summary.ms = ms;
    summary.startedAt = startedAt;
    return summary;
}

QString summaryJson(const RunSummary &summary)
{
    const QString startedAt =
            summary.startedAt.toTimeZone(QTimeZone::UTC).toString(Qt::ISODateWithMs);
    return QStringLiteral("{\n"
                          "  \"runId\": %1,\n"
                          "  \"target\": %2,\n"
                          "  \"result\": %3,\n"
                          "  \"steps\": %4,\n"
                          "  \"failed\": %5,\n"
                          "  \"skipped\": %6,\n"
                          "  \"ms\": %7,\n"
                          "  \"startedAt\": %8\n"
                          "}\n")
            .arg(jsonString(summary.runId), jsonString(summary.target),
                 jsonString(resultWord(summary.result)), QString::number(summary.steps),
                 QString::number(summary.failed), QString::number(summary.skipped),
                 QString::number(summary.ms), jsonString(startedAt));
}

QString shortNote(const QString &type, const QString &message)
{
    static const QRegularExpression bearer(QStringLiteral("Bearer\\s+\\S+"),
                                           QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression jwt(QStringLiteral("eyJ[\\w-]+\\.[\\w-]+\\.[\\w-]*"));
    static const QRegularExpression secretValue(
            QStringLiteral("([\\w-]*(?:token|code|secret|password|signature|credential|key)[\\w-]*)"
                           "=[^&\\s;,]+"),
            QRegularExpression::CaseInsensitiveOption);
    QString text = message;
    text.replace(bearer, QStringLiteral("Bearer <redacted>"));
    text.replace(jwt, QStringLiteral("<redacted>"));
    text.replace(secretValue, QStringLiteral("\\1=<redacted>"));
    text = text.simplified();
    const QString note =
            (type.isEmpty() ? QStringLiteral("Error") : type) + QStringLiteral(": ") + text;
    if (note.size() <= shortNoteLimit)
        return note;
    return note.left(shortNoteLimit - 3) + QStringLiteral("...");
}

QString markerLine(const QString &marker, const QString &value)
{
    return marker + QLatin1Char('=') + value;
}

std::optional<QString> summaryResultIn(const QString &directory)
{
    QFile file(StepLog(directory).summaryFile());
    if (!file.open(QIODevice::ReadOnly))
        return std::nullopt;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    const QJsonValue result = document.object().value(QStringLiteral("result"));
    if (!result.isString())
        return std::nullopt;
    return result.toString();
}

StepLog::StepLog(const QString &directory) : m_directory(directory) { }

QString StepLog::stepsFile() const
{
    return m_directory + QStringLiteral("/steps.jsonl");
}

QString StepLog::summaryFile() const
{
    return m_directory + QStringLiteral("/summary.json");
}

bool StepLog::add(const StepRecord &record)
{
    m_records.append(record);
    return writeWhole(stepsFile(), stepLine(record) + QLatin1Char('\n'),
                      QIODevice::WriteOnly | QIODevice::Append);
}

bool StepLog::replaceLast(const StepRecord &record)
{
    if (m_records.isEmpty())
        return false;
    m_records.last() = record;
    QString text;
    for (const StepRecord &each : std::as_const(m_records))
        text += stepLine(each) + QLatin1Char('\n');
    QSaveFile file(stepsFile());
    if (!file.open(QIODevice::WriteOnly))
        return false;
    const QByteArray bytes = text.toUtf8();
    if (file.write(bytes) != bytes.size())
        return false;
    return file.commit();
}

bool StepLog::writeSummary(const RunSummary &summary) const
{
    return writeWhole(summaryFile(), summaryJson(summary),
                      QIODevice::WriteOnly | QIODevice::Truncate);
}

} // namespace QuickUiTest
