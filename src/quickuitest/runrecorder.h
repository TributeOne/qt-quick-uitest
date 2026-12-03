// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

// What a run records, as the QML type RunRecorder of the module
// QuickUiTest: the step log, the picture of each step with its click
// marks, the QML warnings raised while a step runs, the summary and the
// two marker lines. ScenarioRunner.qml drives it; a scenario never calls it.

#pragma once

#include <QDateTime>
#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QPointF>
#include <QPointer>
#include <QQmlError>
#include <QQuickItem>
#include <QQuickWindow>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include "selection.h"
#include "steplog.h"

class RunRecorder : public QObject
{
    Q_OBJECT
    QML_ELEMENT

public:
    explicit RunRecorder(QObject *parent = nullptr);

    // Starts a run. settings: outputDir (the run folder, created when
    // missing; must not hold a run already), runId, target, and the names
    // of the two stdout markers, outputMarker and resultMarker (an empty
    // name prints no line). Returns what is wrong, or an empty string.
    Q_INVOKABLE QString begin(const QVariantMap &settings);

    // Whether begin() started a run that finish() has not ended.
    Q_INVOKABLE bool running() const { return m_running; }

    // Which of scenarios (objects with name, mutating, required, onlyWhenNamed)
    // run for the comma list names: { selected: [positions], problem }.
    // problem names the unknown names, with namesSource as their origin.
    Q_INVOKABLE QVariantMap plan(const QVariantList &scenarios, const QString &names,
                                 const QString &namesSource) const;

    // The note of a scenario's skipped record, empty when it runs.
    Q_INVOKABLE QString skipNote(const QVariantMap &scenario, const QString &stoppedBy,
                                 bool mutationsAllowed) const;

    // Remembers a click at (x, y) of item for the next picture of the
    // item's window.
    Q_INVOKABLE void clicked(QQuickItem *item, qreal x, qreal y);

    // Forgets the clicks remembered so far: none of them marks a later
    // picture. The runner calls it at the end of each scenario.
    Q_INVOKABLE void clearClicks() { m_clicks.clear(); }

    // Adds a record with the next index; status is ok, failed or skipped.
    // With a window the step's line is written first, naming its picture,
    // and the picture is taken after it, with a mark at every click in
    // that window since the record before: a grab that hangs or crashes
    // still leaves the step in the log. A picture that cannot be taken
    // leaves no file; the step's line is then replaced by one without a
    // screenshot that says so in its note, never hiding the step's own
    // status. Every record spends the clicks before it, with a picture or
    // without. Returns the picture's file name, or an empty string.
    Q_INVOKABLE QString record(const QString &scenario, const QString &step, const QString &status,
                               qreal ms, const QString &note, QQuickWindow *window = nullptr);

    // A step begins: QML warnings raised since the last step ended belong
    // to no step and are kept for takeStrayWarnings().
    Q_INVOKABLE void beginStep();

    // The QML warnings raised since beginStep(), as "File.qml:line: text".
    Q_INVOKABLE QStringList takeWarnings();

    // The QML warnings no step took.
    Q_INVOKABLE QStringList takeStrayWarnings();

    // shortNote() of the pure part: the note of an error.
    Q_INVOKABLE QString noteOf(const QString &type, const QString &message) const;

    // Ends the run: writes summary.json and prints the two marker lines.
    // Returns the result word. A step line or a summary that could not be
    // written makes the result failed, whatever the steps say, with a line
    // on stderr.
    Q_INVOKABLE QString finish(bool notReady);

    // The marker lines printed since the last begin(), in order.
    Q_INVOKABLE QStringList markerLines() const { return m_markerLines; }

    // "2 of 9 steps failed (first: scenario/step); see <steps file>", empty
    // when no step failed; and that the step log or the summary could not
    // be written, when that happened.
    Q_INVOKABLE QString failureText() const;

    // The object named objectName under root (a window or an item): in the
    // visual tree, popups included, the first one that shows (visible
    // itself and through every ancestor), else the first one; then the
    // QObject tree. Null when there is none. A name can stand on a page
    // hidden under another one and on the page on top: the one that shows
    // is the one meant.
    Q_INVOKABLE QObject *find(QObject *root, const QString &objectName) const;

    // Every item named objectName in the visual tree under root, in
    // drawing order.
    Q_INVOKABLE QList<QObject *> findAll(QObject *root, const QString &objectName) const;

    // The run folder.
    Q_INVOKABLE QString outputDir() const { return m_log.directory(); }

private:
    struct Click
    {
        QPointer<QQuickWindow> window;
        QPointF point;
    };

    QString openFolder(const QString &directory);
    void hearWarnings(const QList<QQmlError> &warnings);
    QString takePicture(QQuickWindow *window, const QString &fileName);
    void printMarker(const QString &marker, const QString &value);
    void writeFailed(const char *what);

    QuickUiTest::StepLog m_log;
    QString m_runId;
    QString m_target;
    QString m_outputMarker;
    QString m_resultMarker;
    QDateTime m_startedAt;
    QElapsedTimer m_watch;
    bool m_running = false;
    bool m_listening = false;
    // A step line or the summary could not be written.
    bool m_writeFailed = false;
    QStringList m_markerLines;
    QList<Click> m_clicks;
    QStringList m_warnings;
    QStringList m_strayWarnings;
};
