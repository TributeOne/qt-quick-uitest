// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

// The protocol of a run: steps.jsonl (one JSON object per step) and
// summary.json in the run's folder, and the two marker lines on stdout.
//
// The encoding is pure; StepLog only appends to the files. Nothing in the
// protocol is ever a token, a code or a credential: notes are short facts,
// and an error becomes a note only through shortNote().

#pragma once

#include <QDateTime>
#include <QList>
#include <QString>

#include <optional>

namespace QuickUiTest {

// How a step ended.
enum class StepStatus { Ok, Failed, Skipped };

// "ok", "failed", "skipped".
QString statusWord(StepStatus status);

// The status of word; nothing for any other word.
std::optional<StepStatus> statusOf(const QString &word);

// How a run ended, as summary.json and the result marker say it.
enum class RunResult { Passed, Failed, NotReady };

// "passed", "failed", "not-ready".
QString resultWord(RunResult result);

// One line of steps.jsonl.
struct StepRecord
{
    // The step's number in the run, from 1; also the picture's prefix.
    int index = 0;
    QString scenario;
    QString step;
    StepStatus status = StepStatus::Ok;
    // A short fact, may be empty.
    QString note;
    // The file name of the picture in the run's folder; a null string when
    // the step has none.
    QString screenshot;
    // How long the step took, in milliseconds.
    qint64 ms = 0;
};

// record as one line of steps.jsonl, without the line break. The keys and
// their order: index, scenario, step, status, note, screenshot, ms.
QString stepLine(const StepRecord &record);

// The result of a run with records: not ready wins, then any failed step.
RunResult resultOf(const QList<StepRecord> &records, bool notReady);

// The content of summary.json.
struct RunSummary
{
    QString runId;
    QString target;
    RunResult result = RunResult::Failed;
    int steps = 0;
    int failed = 0;
    int skipped = 0;
    qint64 ms = 0;
    QDateTime startedAt;

    // The summary of records, counting the failed and skipped steps.
    static RunSummary of(const QList<StepRecord> &records, const QString &runId,
                         const QString &target, RunResult result, qint64 ms,
                         const QDateTime &startedAt);
};

// summary as the text of summary.json: two spaces of indent, the keys in
// the order runId, target, result, steps, failed, skipped, ms, startedAt
// (UTC, ISO 8601), a line break at the end.
QString summaryJson(const RunSummary &summary);

// The longest note shortNote() gives.
constexpr int shortNoteLimit = 240;

// A note for an error of type with message: "type: message" on one line,
// with bearer tokens, JWTs and the values of secret-looking parameters
// replaced, at most shortNoteLimit characters.
QString shortNote(const QString &type, const QString &message);

// One marker line for a start script: "<marker>=<value>".
QString markerLine(const QString &marker, const QString &value);

// The result word in the summary.json of the run folder directory; nothing
// when the file is missing, is no JSON object or has no result.
std::optional<QString> summaryResultIn(const QString &directory);

// Appends the run's records to steps.jsonl in a folder and writes
// summary.json at the end.
class StepLog
{
public:
    explicit StepLog(const QString &directory = QString());

    QString directory() const { return m_directory; }
    QString stepsFile() const;
    QString summaryFile() const;

    // Every record added so far, in order.
    const QList<StepRecord> &records() const { return m_records; }

    // The index the next record gets.
    int nextIndex() const { return int(m_records.size()) + 1; }

    // Adds record and appends its line at once (written and flushed), so a
    // run that hangs or crashes still leaves the steps before. False when
    // the line could not be written; the record is kept either way.
    bool add(const StepRecord &record);

    // Replaces the record added last and rewrites steps.jsonl as a whole
    // (through a temporary file, so the log is never half written). For a
    // step whose line was written before its picture and whose picture then
    // failed. False when there is no record or the file could not be
    // written; the record is replaced in memory either way.
    bool replaceLast(const StepRecord &record);

    // Writes summary.json; false when that failed.
    bool writeSummary(const RunSummary &summary) const;

private:
    QString m_directory;
    QList<StepRecord> m_records;
};

} // namespace QuickUiTest
