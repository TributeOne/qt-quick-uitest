// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

// What a scenario file reads from the run: the QML singleton ScenarioRun of
// the module CounterScenarios. The values are the checked environment, set
// once by main() before any QML loads. The names of the variables and of the
// marker lines are this app's own; the harness knows none of them.

#pragma once

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

// The variables the program reads, as its start scripts set them.
inline constexpr char runIdVariable[] = "COUNTER_TEST_RUN_ID";
inline constexpr char outputDirVariable[] = "COUNTER_TEST_OUTPUT_DIR";
inline constexpr char scenariosVariable[] = "COUNTER_TEST_SCENARIOS";

struct ScenarioRunValues
{
    // The run's name in summary.json.
    QString runId;
    // The run folder, absolute.
    QString outputDir;
    // The scenarios to run as a comma list; empty: all.
    QString scenarios;
};

class ScenarioRun : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QString runId READ runId CONSTANT FINAL)
    // The run folder: steps.jsonl, summary.json and the pictures.
    Q_PROPERTY(QString outputDir READ outputDir CONSTANT FINAL)
    // The scenarios to run as a comma list (empty: all), and the variable
    // they come from.
    Q_PROPERTY(QString scenarios READ scenarios CONSTANT FINAL)
    Q_PROPERTY(QString scenariosVariable READ scenariosVariableName CONSTANT FINAL)
    // The stdout marker lines the start scripts read.
    Q_PROPERTY(QString outputMarker READ outputMarker CONSTANT FINAL)
    Q_PROPERTY(QString resultMarker READ resultMarker CONSTANT FINAL)

public:
    using QObject::QObject;

    // The run's values; main() sets them once, before Qt Quick Test starts.
    static void setValues(const ScenarioRunValues &values) { s_values = values; }

    QString runId() const { return s_values.runId; }
    QString outputDir() const { return s_values.outputDir; }
    QString scenarios() const { return s_values.scenarios; }
    QString scenariosVariableName() const { return QString::fromLatin1(scenariosVariable); }
    QString outputMarker() const { return QStringLiteral("COUNTER_TEST_OUTPUT"); }
    QString resultMarker() const { return QStringLiteral("COUNTER_TEST_RESULT"); }

private:
    static inline ScenarioRunValues s_values;
};
