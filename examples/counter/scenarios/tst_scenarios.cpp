// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

// The example's scenario program: Qt Quick Test runs tst_scenarios.qml
// (QUICK_TEST_SOURCE_DIR: this folder on a desktop, the resource
// ":/scenarios" in the iPhone bundle), which drives the app's window (the
// module Counter) through ordered scenarios, with the harness recording a
// step log and a picture per step.
//
// It reads:
//   COUNTER_TEST_RUN_ID      required: the run's name, a plain file name;
//   COUNTER_TEST_OUTPUT_DIR  the run folder. Without it, as on an iPhone,
//                            where nobody can name a path inside the app's
//                            container, the run folder is
//                            <the app's data directory>/integration-runs/<run id>;
//   COUNTER_TEST_SCENARIOS   optional: the scenarios to run, a comma list.
//
// Exit codes: 0 passed, 1 failed, 2 a missing or bad value (nothing
// started). The code follows the run's summary.json, which is also what a
// start script copies back from the iPhone and reads.

#include "scenariorun.h"

#include "quickuitest/config.h"
#include "quickuitest/rundefaults.h"
#include "quickuitest/runfiles.h"
#include "quickuitest/steplog.h"

#include <QStandardPaths>
#include <QString>
#include <QtQml/QQmlExtensionPlugin>
#include <QtQuickTest>

#include <cstdio>

// The app's QML module and the harness's are static libraries.
Q_IMPORT_QML_PLUGIN(CounterPlugin)
Q_IMPORT_QML_PLUGIN(QuickUiTestPlugin)

namespace {

constexpr int failed = 1;
constexpr int usageError = 2;

} // namespace

int main(int argc, char **argv)
{
    // Before the application object: offscreen on a desktop, the basic
    // render loop on an iPhone, each unless the caller chose.
    QuickUiTest::applyRunDefaults();

    QuickUiTest::ConfigReader reader = QuickUiTest::ConfigReader::fromEnvironment();
    ScenarioRunValues values;
    values.runId = reader.word(QString::fromLatin1(runIdVariable), QStringLiteral("the run"));
    // Where the app keeps its data; the run folder's default lies under it.
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
        + QLatin1Char('/') + QStringLiteral(COUNTER_APP_ID);
    reader.setDefault(QString::fromLatin1(outputDirVariable),
                      QuickUiTest::runPlacesUnder(dataDir, values.runId).runDir);
    values.outputDir = reader.required(QString::fromLatin1(outputDirVariable),
                                       QStringLiteral("name the run folder"));
    values.scenarios = reader.text(QString::fromLatin1(scenariosVariable));
    if (!reader.ok()) {
        const QString text = reader.errorText(QStringLiteral("counter_scenarios cannot start:"));
        std::fputs(qPrintable(text + QLatin1Char('\n')), stderr);
        return usageError;
    }
    ScenarioRun::setValues(values);

    QTEST_SET_MAIN_SOURCE_PATH
    const int code = quick_test_main(argc, argv, "counter_scenarios", QUICK_TEST_SOURCE_DIR);

    // The run's own word decides; without a summary (a crash, an early way
    // out of Qt Quick Test) the run failed.
    const QString result = QuickUiTest::summaryResultIn(values.outputDir).value_or(QString());
    if (result == QuickUiTest::resultWord(QuickUiTest::RunResult::Passed) && code == 0)
        return 0;
    return failed;
}
