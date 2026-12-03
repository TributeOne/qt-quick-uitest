// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "runrecorder.h"

#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QQmlEngine>

#include <cstdio>

#include "clickmarks.h"
#include "names.h"

using namespace QuickUiTest;

namespace {

ScenarioInfo scenarioInfoOf(const QVariantMap &scenario)
{
    ScenarioInfo info;
    info.name = scenario.value(QStringLiteral("name")).toString();
    info.mutating = scenario.value(QStringLiteral("mutating")).toBool();
    info.required = scenario.value(QStringLiteral("required")).toBool();
    info.onlyWhenNamed = scenario.value(QStringLiteral("onlyWhenNamed")).toBool();
    return info;
}

QQuickItem *visualRootOf(QObject *root)
{
    if (auto *window = qobject_cast<QQuickWindow *>(root))
        return window->contentItem();
    return qobject_cast<QQuickItem *>(root);
}

// Every item named objectName under item, in drawing order.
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

RunRecorder::RunRecorder(QObject *parent) : QObject(parent) { }

void RunRecorder::printMarker(const QString &marker, const QString &value)
{
    if (marker.isEmpty())
        return;
    const QString line = markerLine(marker, value);
    m_markerLines.append(line);
    // A start script reads these lines from stdout.
    std::fputs(qPrintable(line + QLatin1Char('\n')), stdout);
    std::fflush(stdout);
}

void RunRecorder::writeFailed(const char *what)
{
    m_writeFailed = true;
    // Straight to stderr: the run's own log is what failed.
    std::fprintf(stderr, "RunRecorder: %s could not be written; the run counts as failed\n", what);
    std::fflush(stderr);
}

QString RunRecorder::openFolder(const QString &directory)
{
    if (directory.isEmpty())
        return QStringLiteral("The run has no output folder.");
    if (!QDir().mkpath(directory))
        return QStringLiteral("The run folder cannot be created.");
    m_log = StepLog(QDir(directory).absolutePath());
    if (QFileInfo::exists(m_log.stepsFile()) || QFileInfo::exists(m_log.summaryFile()))
        return QStringLiteral("The run folder holds a run already: pass a new one.");
    return QString();
}

QString RunRecorder::begin(const QVariantMap &settings)
{
    m_runId = settings.value(QStringLiteral("runId")).toString();
    m_target = settings.value(QStringLiteral("target")).toString();
    m_outputMarker = settings.value(QStringLiteral("outputMarker")).toString();
    m_resultMarker = settings.value(QStringLiteral("resultMarker")).toString();
    m_markerLines.clear();
    m_writeFailed = false;
    const QString problem = openFolder(settings.value(QStringLiteral("outputDir")).toString());
    if (!problem.isEmpty()) {
        // No folder to write a summary into: the result marker alone says
        // that the run failed.
        printMarker(m_resultMarker, resultWord(RunResult::Failed));
        return problem;
    }
    m_startedAt = QDateTime::currentDateTimeUtc();
    m_watch.start();
    m_clicks.clear();
    m_warnings.clear();
    m_strayWarnings.clear();
    if (!m_listening) {
        // Binding errors, TypeErrors and ReferenceErrors of this engine's
        // QML; console.warn() and C++ warnings do not come this way.
        if (QQmlEngine *engine = qmlEngine(this)) {
            connect(engine, &QQmlEngine::warnings, this, &RunRecorder::hearWarnings);
            m_listening = true;
        }
    }
    m_running = true;
    return QString();
}

QVariantMap RunRecorder::plan(const QVariantList &scenarios, const QString &names,
                              const QString &namesSource) const
{
    QList<ScenarioInfo> infos;
    for (const QVariant &scenario : scenarios)
        infos.append(scenarioInfoOf(scenario.toMap()));
    const QStringList wanted = parseScenarioNames(names);
    QVariantList selected;
    const QList<int> positions = selectScenarios(infos, wanted);
    for (const int position : positions)
        selected.append(position);
    const QStringList unknown = unknownScenarioNames(infos, wanted);
    return {
        { QStringLiteral("selected"), selected },
        { QStringLiteral("problem"),
          unknown.isEmpty() ? QString() : unknownScenariosMessage(namesSource, unknown, infos) },
    };
}

QString RunRecorder::skipNote(const QVariantMap &scenario, const QString &stoppedBy,
                              bool mutationsAllowed) const
{
    return QuickUiTest::skipNote(scenarioInfoOf(scenario), stoppedBy, mutationsAllowed, m_target);
}

void RunRecorder::clicked(QQuickItem *item, qreal x, qreal y)
{
    if (!item || !item->window())
        return;
    m_clicks.append(Click{ item->window(), item->mapToScene(QPointF(x, y)) });
}

QString RunRecorder::record(const QString &scenario, const QString &step, const QString &status,
                            qreal ms, const QString &note, QQuickWindow *window)
{
    StepRecord record;
    record.index = m_log.nextIndex();
    record.scenario = scenario;
    record.step = step;
    // An unknown word is the caller's bug; it never reads as ok.
    record.status = statusOf(status).value_or(StepStatus::Failed);
    record.note = note;
    record.ms = qRound64(ms);
    if (window)
        record.screenshot = screenshotFileName(record.index, scenario, step);
    // The line first: a grab that hangs or crashes leaves the step logged.
    if (!m_log.add(record))
        writeFailed("a line of the step log");
    if (window) {
        const QString problem = takePicture(window, record.screenshot);
        if (!problem.isEmpty()) {
            const QString missing = QStringLiteral("no screenshot (%1)").arg(problem);
            record.note =
                    record.note.isEmpty() ? missing : record.note + QStringLiteral("; ") + missing;
            record.screenshot = QString();
            if (!m_log.replaceLast(record))
                writeFailed("the step log");
        }
    }
    // Every click before this record is spent, with a picture or without:
    // it must not show up on a later picture.
    m_clicks.clear();
    return record.screenshot;
}

QString RunRecorder::takePicture(QQuickWindow *window, const QString &fileName)
{
    QImage image = window->grabWindow();
    if (image.isNull())
        return QStringLiteral("the window gave no image");
    QList<QPointF> points;
    for (const Click &click : std::as_const(m_clicks)) {
        if (click.window == window)
            points.append(click.point);
    }
    // Click points are in the window's device-independent coordinates;
    // the image has the window's device pixel ratio as many pixels.
    paintClickMarks(image, points, window->effectiveDevicePixelRatio());
    if (!image.save(m_log.directory() + QLatin1Char('/') + fileName, "PNG"))
        return QStringLiteral("the file could not be written");
    return QString();
}

void RunRecorder::hearWarnings(const QList<QQmlError> &warnings)
{
    if (!m_running)
        return;
    for (const QQmlError &warning : warnings) {
        // The file's name without its folder: a source path can name the
        // user.
        const QString file = warning.url().fileName();
        QString text = warning.description();
        if (!file.isEmpty()) {
            text = warning.line() > 0
                    ? QStringLiteral("%1:%2: %3").arg(file).arg(warning.line()).arg(text)
                    : QStringLiteral("%1: %2").arg(file, text);
        }
        m_warnings.append(text);
    }
}

void RunRecorder::beginStep()
{
    m_strayWarnings.append(m_warnings);
    m_warnings.clear();
}

QStringList RunRecorder::takeWarnings()
{
    const QStringList taken = m_warnings;
    m_warnings.clear();
    return taken;
}

QStringList RunRecorder::takeStrayWarnings()
{
    QStringList taken = m_strayWarnings;
    taken.append(m_warnings);
    m_strayWarnings.clear();
    m_warnings.clear();
    return taken;
}

QString RunRecorder::noteOf(const QString &type, const QString &message) const
{
    return shortNote(type, message);
}

QString RunRecorder::finish(bool notReady)
{
    // An incomplete log never reads as passed, nor as merely not ready.
    RunResult result = m_writeFailed ? RunResult::Failed : resultOf(m_log.records(), notReady);
    const RunSummary summary =
            RunSummary::of(m_log.records(), m_runId, m_target, result,
                           m_watch.isValid() ? m_watch.elapsed() : 0, m_startedAt);
    if (!m_log.writeSummary(summary)) {
        writeFailed("the summary");
        result = RunResult::Failed;
    }
    m_running = false;
    printMarker(m_outputMarker, m_log.directory());
    printMarker(m_resultMarker, resultWord(result));
    return resultWord(result);
}

QString RunRecorder::failureText() const
{
    int failed = 0;
    QString first;
    for (const StepRecord &record : m_log.records()) {
        if (record.status != StepStatus::Failed)
            continue;
        if (failed == 0)
            first = record.scenario + QLatin1Char('/') + record.step;
        ++failed;
    }
    QStringList parts;
    if (failed > 0) {
        parts.append(QStringLiteral("%1 of %2 steps failed (first: %3); see %4")
                             .arg(failed)
                             .arg(m_log.records().size())
                             .arg(first, m_log.stepsFile()));
    }
    if (m_writeFailed) {
        parts.append(QStringLiteral("The step log or the summary could not be written to %1")
                             .arg(m_log.directory()));
    }
    return parts.join(QStringLiteral(". "));
}

QObject *RunRecorder::find(QObject *root, const QString &objectName) const
{
    if (!root)
        return nullptr;
    if (QQuickItem *visualRoot = visualRootOf(root)) {
        QList<QQuickItem *> found;
        collectNamed(visualRoot, objectName, found);
        // isVisible() is the effective visibility: the item's own and
        // every ancestor's.
        for (QQuickItem *item : std::as_const(found)) {
            if (item->isVisible())
                return item;
        }
        if (!found.isEmpty())
            return found.first();
    }
    return root->findChild<QObject *>(objectName);
}

QList<QObject *> RunRecorder::findAll(QObject *root, const QString &objectName) const
{
    QList<QObject *> all;
    if (QQuickItem *visualRoot = visualRootOf(root)) {
        QList<QQuickItem *> found;
        collectNamed(visualRoot, objectName, found);
        for (QQuickItem *item : std::as_const(found))
            all.append(item);
    }
    return all;
}
