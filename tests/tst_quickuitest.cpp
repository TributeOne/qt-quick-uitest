// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

// Unit tests of the harness's pure parts: file names, the step log and the
// summary, the scenario selection, the config reader, the run folder's request
// and answer files, the click mark and the defaults of a run.

#include <QColor>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTest>

#include "quickuitest/clickmarks.h"
#include "quickuitest/config.h"
#include "quickuitest/names.h"
#include "quickuitest/rundefaults.h"
#include "quickuitest/runfiles.h"
#include "quickuitest/selection.h"
#include "quickuitest/steplog.h"

using namespace QuickUiTest;

namespace {

QList<ScenarioInfo> someScenarios()
{
    return {
        ScenarioInfo{ QStringLiteral("app-start"), false, true, false },
        ScenarioInfo{ QStringLiteral("library"), false, false, false },
        ScenarioInfo{ QStringLiteral("edits"), true, false, false },
        ScenarioInfo{ QStringLiteral("offline-cold"), false, false, true },
    };
}

StepRecord record(int index, StepStatus status)
{
    StepRecord r;
    r.index = index;
    r.scenario = QStringLiteral("f");
    r.step = QStringLiteral("s");
    r.status = status;
    return r;
}

QString readFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return QString();
    return QString::fromUtf8(file.readAll());
}

bool reddish(const QColor &color)
{
    return color.red() > 180 && color.green() < 80 && color.blue() < 80;
}

bool whitish(const QColor &color)
{
    return color.red() > 230 && color.green() > 230 && color.blue() > 230;
}

} // namespace

class QuickUiTestTest : public QObject
{
    Q_OBJECT

private slots:
    // --- names -----------------------------------------------------------

    void namePartKeepsLowercaseLettersDigitsAndSingleDashes_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<QString>("part");
        QTest::newRow("plain") << "app-start" << "app-start";
        QTest::newRow("upper") << "Open Page" << "open-page";
        QTest::newRow("runs of others") << "a  /_ b" << "a-b";
        QTest::newRow("edges") << "--Add Item!--" << "add-item";
        QTest::newRow("digits") << "Step 2" << "step-2";
        QTest::newRow("non-ascii") << QString::fromUtf8("Émile 2") << "mile-2";
        QTest::newRow("nothing left") << "!!!" << "x";
        QTest::newRow("empty") << "" << "x";
    }

    void namePartKeepsLowercaseLettersDigitsAndSingleDashes()
    {
        QFETCH(QString, name);
        QFETCH(QString, part);
        QCOMPARE(screenshotNamePart(name), part);
    }

    void fileNameIsIndexScenarioStepWithAtLeastTwoDigits()
    {
        QCOMPARE(screenshotFileName(1, "app-start", "Shell shows"),
                 QStringLiteral("01-app-start-shell-shows.png"));
        QCOMPARE(screenshotFileName(12, "Library", "rows"), QStringLiteral("12-library-rows.png"));
        QCOMPARE(screenshotFileName(123, "a", "b"), QStringLiteral("123-a-b.png"));
    }

    // --- step log --------------------------------------------------------

    void stepLineHasTheKeysInOrder()
    {
        StepRecord r;
        r.index = 3;
        r.scenario = QStringLiteral("app-start");
        r.step = QStringLiteral("gate");
        r.status = StepStatus::Ok;
        r.note = QStringLiteral("page shown");
        r.screenshot = QStringLiteral("03-app-start-gate.png");
        r.ms = 412;
        QCOMPARE(stepLine(r),
                 QStringLiteral("{\"index\":3,\"scenario\":\"app-start\",\"step\":\"gate\","
                                "\"status\":\"ok\",\"note\":\"page shown\","
                                "\"screenshot\":\"03-app-start-gate.png\",\"ms\":412}"));
    }

    void stepLineWithoutPictureSaysNull()
    {
        StepRecord r = record(1, StepStatus::Skipped);
        QCOMPARE(stepLine(r),
                 QStringLiteral("{\"index\":1,\"scenario\":\"f\",\"step\":\"s\","
                                "\"status\":\"skipped\",\"note\":\"\","
                                "\"screenshot\":null,\"ms\":0}"));
    }

    void stepLineEscapesItsStringsAndStaysOneLine()
    {
        StepRecord r = record(1, StepStatus::Failed);
        r.note = QString::fromUtf8("said \"no\"\nback\\slash\ttab é");
        const QString line = stepLine(r);
        QVERIFY(!line.contains(QLatin1Char('\n')));
        const QJsonDocument parsed = QJsonDocument::fromJson(line.toUtf8());
        QVERIFY(parsed.isObject());
        QCOMPARE(parsed.object().value("note").toString(), r.note);
        QCOMPARE(parsed.object().value("status").toString(), QStringLiteral("failed"));
    }

    void statusWordsGoBothWays()
    {
        QCOMPARE(statusWord(StepStatus::Ok), QStringLiteral("ok"));
        QCOMPARE(statusWord(StepStatus::Failed), QStringLiteral("failed"));
        QCOMPARE(statusWord(StepStatus::Skipped), QStringLiteral("skipped"));
        QVERIFY(statusOf("ok") == StepStatus::Ok);
        QVERIFY(statusOf("failed") == StepStatus::Failed);
        QVERIFY(statusOf("skipped") == StepStatus::Skipped);
        QVERIFY(!statusOf("passed").has_value());
        QVERIFY(!statusOf("").has_value());
    }

    void resultIsNotReadyThenFailedThenPassed()
    {
        const QList<StepRecord> fine{ record(1, StepStatus::Ok), record(2, StepStatus::Skipped) };
        const QList<StepRecord> broken{ record(1, StepStatus::Ok), record(2, StepStatus::Failed) };
        QVERIFY(resultOf(fine, false) == RunResult::Passed);
        QVERIFY(resultOf({}, false) == RunResult::Passed);
        QVERIFY(resultOf(broken, false) == RunResult::Failed);
        QVERIFY(resultOf(broken, true) == RunResult::NotReady);
        QVERIFY(resultOf(fine, true) == RunResult::NotReady);
        QCOMPARE(resultWord(RunResult::Passed), QStringLiteral("passed"));
        QCOMPARE(resultWord(RunResult::Failed), QStringLiteral("failed"));
        QCOMPARE(resultWord(RunResult::NotReady), QStringLiteral("not-ready"));
    }

    void summaryCountsAndKeepsTheKeysInOrder()
    {
        const QList<StepRecord> records{ record(1, StepStatus::Ok), record(2, StepStatus::Failed),
                                         record(3, StepStatus::Skipped),
                                         record(4, StepStatus::Skipped) };
        const QDateTime startedAt(QDate(2026, 12, 1), QTime(17, 15, 3, 120), QTimeZone::UTC);
        const RunSummary summary = RunSummary::of(records, "run-1", "shared", RunResult::Failed,
                                                  9876, startedAt.toOffsetFromUtc(3600));
        QCOMPARE(summary.steps, 4);
        QCOMPARE(summary.failed, 1);
        QCOMPARE(summary.skipped, 2);
        QCOMPARE(summaryJson(summary),
                 QStringLiteral("{\n"
                                "  \"runId\": \"run-1\",\n"
                                "  \"target\": \"shared\",\n"
                                "  \"result\": \"failed\",\n"
                                "  \"steps\": 4,\n"
                                "  \"failed\": 1,\n"
                                "  \"skipped\": 2,\n"
                                "  \"ms\": 9876,\n"
                                "  \"startedAt\": \"2026-12-01T17:15:03.120Z\"\n"
                                "}\n"));
    }

    void shortNoteIsTypeAndMessageOnOneLine()
    {
        QCOMPARE(shortNote("WaitTimeout", "Not  the page\n shown after 20000 ms "),
                 QStringLiteral("WaitTimeout: Not the page shown after 20000 ms"));
        QCOMPARE(shortNote("", "plain"), QStringLiteral("Error: plain"));
    }

    void shortNoteRedactsSecrets()
    {
        const QString note = shortNote(
                "Error",
                "GET https://x.example/a?token=abc123&page=2 with Authorization: Bearer abc.def "
                "and eyJhbGciOiJ.eyJzdWIiOiIx.c2ln and X-Api-Key=k1");
        QVERIFY2(!note.contains("abc123"), qPrintable(note));
        QVERIFY2(!note.contains("abc.def"), qPrintable(note));
        QVERIFY2(!note.contains("eyJhbGci"), qPrintable(note));
        QVERIFY2(!note.contains("k1"), qPrintable(note));
        QVERIFY2(note.contains("token=<redacted>"), qPrintable(note));
        QVERIFY2(note.contains("Bearer <redacted>"), qPrintable(note));
        QVERIFY2(note.contains("page=2"), qPrintable(note));
    }

    void shortNoteIsCutAtTheLimit()
    {
        const QString note = shortNote("Error", QString(1000, QLatin1Char('a')));
        QCOMPARE(note.size(), shortNoteLimit);
        QVERIFY(note.endsWith(QStringLiteral("...")));
    }

    void markerLineIsNameEqualsValue()
    {
        QCOMPARE(markerLine("APP_RESULT", "not-ready"), QStringLiteral("APP_RESULT=not-ready"));
    }

    void stepLogAppendsEachLineAtOnce()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        StepLog log(dir.path());
        QCOMPARE(log.nextIndex(), 1);
        QVERIFY(log.add(record(1, StepStatus::Ok)));
        // On disk before the next step.
        QCOMPARE(readFile(log.stepsFile()), stepLine(record(1, StepStatus::Ok)) + "\n");
        QCOMPARE(log.nextIndex(), 2);
        QVERIFY(log.add(record(2, StepStatus::Failed)));
        QCOMPARE(readFile(log.stepsFile()),
                 stepLine(record(1, StepStatus::Ok)) + "\n"
                         + stepLine(record(2, StepStatus::Failed)) + "\n");
        QCOMPARE(log.records().size(), 2);
        QCOMPARE(log.stepsFile(), dir.path() + "/steps.jsonl");
        QCOMPARE(log.summaryFile(), dir.path() + "/summary.json");
    }

    void stepLogKeepsARecordItCouldNotWrite()
    {
        StepLog log(QStringLiteral("/nonexistent-scenario-harness-dir/run"));
        QVERIFY(!log.add(record(1, StepStatus::Ok)));
        QCOMPARE(log.records().size(), 1);
        QVERIFY(!log.writeSummary(RunSummary{}));
    }

    void summaryIsWrittenAndItsResultReadBack()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(!summaryResultIn(dir.path()).has_value());
        StepLog log(dir.path());
        RunSummary summary;
        summary.runId = "r";
        summary.target = "b";
        summary.result = RunResult::NotReady;
        summary.startedAt = QDateTime::currentDateTimeUtc();
        QVERIFY(log.writeSummary(summary));
        QCOMPARE(readFile(log.summaryFile()), summaryJson(summary));
        QCOMPARE(summaryResultIn(dir.path()).value_or(QString()), QStringLiteral("not-ready"));
    }

    void aBrokenSummaryHasNoResult()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QFile file(dir.path() + "/summary.json");
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("{\"result\": 3");
        file.close();
        QVERIFY(!summaryResultIn(dir.path()).has_value());
    }

    // --- selection -------------------------------------------------------

    void scenarioNamesAreTrimmedAndEmptyOnesDropped()
    {
        QCOMPARE(parseScenarioNames(" a, b ,,c ,"), QStringList({ "a", "b", "c" }));
        QCOMPARE(parseScenarioNames(""), QStringList());
        QCOMPARE(parseScenarioNames(" , "), QStringList());
    }

    void withoutNamesEveryScenarioButTheOnlyWhenNamedOnesRuns()
    {
        QCOMPARE(selectScenarios(someScenarios(), {}), QList<int>({ 0, 1, 2 }));
    }

    void namedScenariosRunInTheOrderOfTheList()
    {
        QCOMPARE(selectScenarios(someScenarios(), { "edits", "app-start" }), QList<int>({ 0, 2 }));
        QCOMPARE(selectScenarios(someScenarios(), { "offline-cold" }), QList<int>({ 3 }));
        QCOMPARE(selectScenarios(someScenarios(), { "nope" }), QList<int>());
    }

    void unknownNamesAreListedInTheirOrder()
    {
        QCOMPARE(unknownScenarioNames(someScenarios(), { "zeta", "library", "alpha" }),
                 QStringList({ "zeta", "alpha" }));
        QCOMPARE(unknownScenarioNames(someScenarios(), {}), QStringList());
        QCOMPARE(unknownScenariosMessage("APP_SCENARIOS", { "zeta", "alpha" }, someScenarios()),
                 QStringLiteral("APP_SCENARIOS names unknown scenarios: zeta, alpha. "
                                "Known: app-start, library, edits, offline-cold."));
    }

    void aScenarioIsSkippedAfterAFailedRequiredOneOrWhenItMayNotWrite()
    {
        const QList<ScenarioInfo> scenarios = someScenarios();
        QCOMPARE(skipNote(scenarios[1], "", true, "b"), QString());
        QCOMPARE(skipNote(scenarios[2], "", true, "b"), QString());
        QCOMPARE(skipNote(scenarios[2], "", false, "shared"),
                 QStringLiteral("mutating; not on shared"));
        QCOMPARE(skipNote(scenarios[1], "", false, "shared"), QString());
        // The failed required scenario wins over the write rule.
        QCOMPARE(skipNote(scenarios[2], "app-start", false, "shared"),
                 QStringLiteral("the required scenario app-start failed"));
        QCOMPARE(skipNote(scenarios[1], "app-start", true, "b"),
                 QStringLiteral("the required scenario app-start failed"));
    }

    // --- config ----------------------------------------------------------

    void aGoodConfigHasNoProblems()
    {
        ConfigReader reader({
                { "T", " shared " },
                { "URL", "https://host.example:8443/base" },
                { "ID", "item_1" },
                { "RUN", "20261201-171503" },
                { "DIR", "/tmp/run" },
                { "SCENARIOS", "a, b" },
        });
        QCOMPARE(reader.oneOf("T", { "b", "shared" }), QStringLiteral("shared"));
        QCOMPARE(reader.httpUrl("URL", "http://127.0.0.1:1").host(),
                 QStringLiteral("host.example"));
        QCOMPARE(reader.word("ID", "the thing"), QStringLiteral("item_1"));
        QCOMPARE(reader.matching("RUN", QRegularExpression("[0-9A-Za-z-]+"), "letters"),
                 QStringLiteral("20261201-171503"));
        QCOMPARE(reader.required("DIR", "name a folder"), QStringLiteral("/tmp/run"));
        QCOMPARE(reader.names("SCENARIOS"), QStringList({ "a", "b" }));
        QCOMPARE(reader.text("MISSING"), QString());
        QVERIFY(reader.ok());
        QCOMPARE(reader.problems(), QStringList());
    }

    void everyProblemIsCollected()
    {
        ConfigReader reader({
                { "T", "prod" },
                { "URL", "ftp://host.example" },
                { "ID", "two words" },
                { "RUN", "a/b" },
                { "DIR", "   " },
        });
        reader.oneOf("T", { "b", "shared" });
        reader.httpUrl("URL", "http://127.0.0.1:1");
        reader.word("ID", "the thing");
        reader.matching("RUN", QRegularExpression("[0-9A-Za-z-]+"),
                        "letters, digits and dashes only");
        reader.required("DIR", "name a folder");
        reader.addProblem("One more.");
        QVERIFY(!reader.ok());
        QCOMPARE(reader.problems(),
                 QStringList({
                         "T must be b or shared, not \"prod\".",
                         "URL must be an http or https URL with a host, for example "
                         "http://127.0.0.1:1.",
                         "ID must name the thing, without spaces.",
                         "RUN must be letters, digits and dashes only.",
                         "DIR must name a folder.",
                         "One more.",
                 }));
        QCOMPARE(reader.errorText("The run cannot start:"),
                 QStringLiteral("The run cannot start:\n- ") + reader.problems().join("\n- "));
    }

    void anEmptyChoiceTakesItsDefaultOrIsAProblem()
    {
        ConfigReader reader({ { "T", "" } });
        QCOMPARE(reader.oneOf("T", { "b", "shared" }), QString());
        QCOMPARE(reader.problems(), QStringList({ "T must be b or shared, not \"\"." }));

        ConfigReader withDefault({ { "T", "" } });
        withDefault.setDefault("T", "b");
        QCOMPARE(withDefault.oneOf("T", { "b", "shared" }), QStringLiteral("b"));
        QVERIFY(withDefault.ok());
    }

    void aMissingOrEmptyValueTakesItsDefault()
    {
        ConfigReader reader({ { "GIVEN", " given " }, { "EMPTY", "   " } });
        reader.setDefault("GIVEN", "default");
        reader.setDefault("EMPTY", " /data/profile ");
        reader.setDefault("MISSING", "item_1");
        QCOMPARE(reader.text("GIVEN"), QStringLiteral("given"));
        // Trimmed, as a given value is.
        QCOMPARE(reader.text("EMPTY"), QStringLiteral("/data/profile"));
        QCOMPARE(reader.required("EMPTY", "name a folder"), QStringLiteral("/data/profile"));
        QCOMPARE(reader.word("MISSING", "the thing"), QStringLiteral("item_1"));
        QCOMPARE(reader.text("OTHER"), QString());
        QVERIFY(reader.ok());
    }

    void aDefaultIsCheckedLikeAGivenValue()
    {
        ConfigReader reader({});
        reader.setDefault("T", "prod");
        reader.setDefault("URL", "host.example");
        reader.oneOf("T", { "b", "shared" });
        reader.httpUrl("URL", "http://127.0.0.1:1");
        QCOMPARE(reader.problems(),
                 QStringList({
                         "T must be b or shared, not \"prod\".",
                         "URL must be an http or https URL with a host, for example "
                         "http://127.0.0.1:1.",
                 }));
    }

    void anEmptyDefaultIsNoDefault()
    {
        ConfigReader reader({});
        reader.setDefault("DIR", "/data/run");
        reader.setDefault("DIR", "  ");
        QCOMPARE(reader.required("DIR", "name a folder"), QString());
        QCOMPARE(reader.problems(), QStringList({ "DIR must name a folder." }));
    }

    void aUrlNeedsASchemeAndAHost_data()
    {
        QTest::addColumn<QString>("value");
        QTest::addColumn<bool>("good");
        QTest::newRow("http") << "http://127.0.0.1:23000" << true;
        QTest::newRow("https") << "https://host.example" << true;
        QTest::newRow("missing") << "" << false;
        QTest::newRow("no scheme") << "host.example" << false;
        QTest::newRow("no host") << "http://" << false;
        QTest::newRow("other scheme") << "file:///tmp/x" << false;
        QTest::newRow("spaces") << "http://a b" << false;
    }

    void aUrlNeedsASchemeAndAHost()
    {
        QFETCH(QString, value);
        QFETCH(bool, good);
        ConfigReader reader({ { "URL", value } });
        const QUrl url = reader.httpUrl("URL", "http://127.0.0.1:1");
        QCOMPARE(reader.ok(), good);
        QCOMPARE(url.isValid() && !url.isEmpty(), good);
    }

    void aPatternMustMatchTheWholeValue()
    {
        ConfigReader reader({ { "RUN", "abc-1 " }, { "BAD", "abc 1" }, { "NONE", "" } });
        const QRegularExpression pattern("[0-9A-Za-z-]+");
        QCOMPARE(reader.matching("RUN", pattern, "x"), QStringLiteral("abc-1"));
        QVERIFY(reader.ok());
        reader.matching("BAD", pattern, "x");
        reader.matching("NONE", pattern, "x");
        QCOMPARE(reader.problems().size(), 2);
    }

    // --- click marks -----------------------------------------------------

    void theMarkIsCenteredOnTheClickInPixels()
    {
        const ClickMark one = clickMarkAt(QPointF(100, 50), 1.0);
        QCOMPARE(one.center, QPointF(100, 50));
        const ClickMark two = clickMarkAt(QPointF(100, 50), 2.0);
        QCOMPARE(two.center, QPointF(200, 100));
        // The same size in points on every screen.
        QCOMPARE(two.ringRadius, one.ringRadius * 2);
        QCOMPARE(two.lineWidth, one.lineWidth * 2);
        QCOMPARE(two.outlineWidth, one.outlineWidth * 2);
        QVERIFY(one.outlineWidth > one.lineWidth);
        QCOMPARE(one.arms.size(), 4);
        QCOMPARE(two.arms.size(), 4);
    }

    void theArmsPointAtTheCenterAndLeaveAGap()
    {
        const ClickMark mark = clickMarkAt(QPointF(40, 40), 1.0);
        for (const QLineF &arm : mark.arms) {
            // Each arm lies on a line through the center: horizontal or
            // vertical, starting off the center and reaching past the ring.
            const bool horizontal = qFuzzyCompare(arm.y1(), 40.0) && qFuzzyCompare(arm.y2(), 40.0);
            const bool vertical = qFuzzyCompare(arm.x1(), 40.0) && qFuzzyCompare(arm.x2(), 40.0);
            QVERIFY(horizontal != vertical);
            const qreal near = QLineF(mark.center, arm.p1()).length();
            const qreal far = QLineF(mark.center, arm.p2()).length();
            QVERIFY(near > 0);
            QVERIFY(near < mark.ringRadius);
            QVERIFY(far > mark.ringRadius);
        }
    }

    void theMarkIsPaintedRedOverWhiteAtTheClick_data()
    {
        QTest::addColumn<qreal>("scale");
        QTest::newRow("1x") << 1.0;
        QTest::newRow("2x") << 2.0;
    }

    void theMarkIsPaintedRedOverWhiteAtTheClick()
    {
        QFETCH(qreal, scale);
        const QColor ground(20, 60, 200);
        QImage image(QSize(200, 120) * scale, QImage::Format_RGB32);
        image.setDevicePixelRatio(scale);
        image.fill(ground);
        const QPointF click(120, 70);
        paintClickMarks(image, { click }, scale);
        QCOMPARE(image.devicePixelRatio(), scale);

        const ClickMark mark = clickMarkAt(click, scale);
        const QPoint center = mark.center.toPoint();
        // The clicked pixel itself is not covered.
        QCOMPARE(image.pixelColor(center), ground);
        for (const QLineF &arm : mark.arms) {
            // Beyond the ring, which crosses each arm near its middle.
            const QPointF middle = arm.pointAt(0.85);
            QVERIFY2(reddish(image.pixelColor(middle.toPoint())),
                     qPrintable(image.pixelColor(middle.toPoint()).name()));
            // Just beside the red line: the white outline.
            const QPointF beside = arm.dx() != 0
                    ? middle + QPointF(0, (mark.lineWidth + mark.outlineWidth) / 4)
                    : middle + QPointF((mark.lineWidth + mark.outlineWidth) / 4, 0);
            QVERIFY2(whitish(image.pixelColor(beside.toPoint())),
                     qPrintable(image.pixelColor(beside.toPoint()).name()));
        }
        // The ring, on a diagonal where no arm is.
        const QPointF onRing = mark.center + QPointF(1, 1) * (mark.ringRadius / std::sqrt(2.0));
        QVERIFY2(reddish(image.pixelColor(onRing.toPoint())),
                 qPrintable(image.pixelColor(onRing.toPoint()).name()));
        // Far from the click nothing changed.
        QCOMPARE(image.pixelColor(QPoint(5, 5) * scale), ground);
        QCOMPARE(image.pixelColor(QPoint(40, 100) * scale), ground);
    }

    void aClickOutsideTheImageLeavesItUsable()
    {
        QImage image(100, 100, QImage::Format_RGB32);
        image.fill(Qt::black);
        paintClickMarks(image, { QPointF(-500, -500), QPointF(99, 99) }, 1.0);
        QCOMPARE(image.size(), QSize(100, 100));
        QCOMPARE(image.pixelColor(10, 10), QColor(Qt::black));
    }

    // --- the step log's last line ----------------------------------------

    void theLastLineIsReplacedAndTheLinesBeforeStay()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        StepLog log(dir.path());
        StepRecord one = record(1, StepStatus::Ok);
        one.screenshot = QStringLiteral("01-f-s.png");
        StepRecord two = record(2, StepStatus::Failed);
        two.screenshot = QStringLiteral("02-f-s.png");
        QVERIFY(log.add(one));
        QVERIFY(log.add(two));
        QCOMPARE(readFile(log.stepsFile()),
                 stepLine(one) + QLatin1Char('\n') + stepLine(two) + QLatin1Char('\n'));
        two.screenshot = QString();
        two.note = QStringLiteral("no screenshot (the window gave no image)");
        QVERIFY(log.replaceLast(two));
        QCOMPARE(readFile(log.stepsFile()),
                 stepLine(one) + QLatin1Char('\n') + stepLine(two) + QLatin1Char('\n'));
        QCOMPARE(log.records().size(), 2);
        QCOMPARE(log.records().last().note, two.note);
        QCOMPARE(log.nextIndex(), 3);
    }

    void replacingTheLastLineOfAnEmptyLogDoesNothing()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        StepLog log(dir.path());
        QVERIFY(!log.replaceLast(record(1, StepStatus::Ok)));
        QVERIFY(!QFile::exists(log.stepsFile()));
    }

    // --- a URL of this machine -------------------------------------------

    void aLoopbackUrlNamesThisMachine_data()
    {
        QTest::addColumn<QString>("url");
        QTest::addColumn<bool>("local");
        QTest::newRow("localhost") << QStringLiteral("http://localhost:23000") << true;
        QTest::newRow("LOCALHOST") << QStringLiteral("http://LOCALHOST:23000/") << true;
        QTest::newRow("127.0.0.1") << QStringLiteral("http://127.0.0.1:23000") << true;
        QTest::newRow("127.x") << QStringLiteral("http://127.8.9.1") << true;
        QTest::newRow("[::1]") << QStringLiteral("http://[::1]:23000") << true;
        QTest::newRow("https localhost") << QStringLiteral("https://localhost") << true;
        QTest::newRow("a lambda url")
                << QStringLiteral("https://abc.lambda-url.eu-central-1.on.aws") << false;
        QTest::newRow("a LAN address") << QStringLiteral("http://192.168.1.20:23000") << false;
        QTest::newRow("0.0.0.0") << QStringLiteral("http://0.0.0.0:23000") << false;
        QTest::newRow("localhost as a label")
                << QStringLiteral("http://localhost.example.com") << false;
        QTest::newRow("localhost as user info")
                << QStringLiteral("http://localhost@example.com") << false;
        QTest::newRow("127.0.0.1 as a label")
                << QStringLiteral("http://127.0.0.1.example.com") << false;
        QTest::newRow("no host") << QStringLiteral("http://") << false;
        QTest::newRow("empty") << QString() << false;
        QTest::newRow("not a URL") << QStringLiteral("localhost") << false;
    }

    void aLoopbackUrlNamesThisMachine()
    {
        QFETCH(QString, url);
        QFETCH(bool, local);
        QCOMPARE(isLoopbackUrl(QUrl(url)), local);
    }

    // --- run files -------------------------------------------------------

    void aRunFileIsWrittenReadTrimmedAndRemoved()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString name = QStringLiteral("open-page");
        QCOMPARE(readRunFile(dir.path(), name), QString());
        QVERIFY(writeRunFile(dir.path(), name, QStringLiteral("  123456\n")));
        QCOMPARE(readFile(dir.filePath(name)), QStringLiteral("  123456\n"));
        QCOMPARE(readRunFile(dir.path(), name), QStringLiteral("123456"));
        QVERIFY(writeRunFile(dir.path(), name, QStringLiteral("ok")));
        QCOMPARE(readRunFile(dir.path(), name), QStringLiteral("ok"));
        QVERIFY(removeRunFile(dir.path(), name));
        QVERIFY(!QFile::exists(dir.filePath(name)));
        QCOMPARE(readRunFile(dir.path(), name), QString());
        // Gone already: still true.
        QVERIFY(removeRunFile(dir.path(), name));
    }

    void aRunFileNameIsAPlainFileName_data()
    {
        QTest::addColumn<QString>("name");
        QTest::newRow("empty") << QString();
        QTest::newRow("up") << QStringLiteral("../outside");
        QTest::newRow("folder") << QStringLiteral("sub/file");
        QTest::newRow("backslash") << QStringLiteral("sub\\file");
        QTest::newRow("hidden") << QStringLiteral(".hidden");
        QTest::newRow("dots") << QStringLiteral("..");
    }

    void aRunFileNameIsAPlainFileName()
    {
        QFETCH(QString, name);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QCOMPARE(runFilePath(dir.path(), name), QString());
        QVERIFY(!writeRunFile(dir.path(), name, QStringLiteral("x")));
        QCOMPARE(readRunFile(dir.path(), name), QString());
        QVERIFY(!removeRunFile(dir.path(), name));
        QVERIFY(QDir(dir.path()).entryList(QDir::Files | QDir::Hidden).isEmpty());
    }

    void aRunFileNeedsARunFolder()
    {
        const QString name = QStringLiteral("answer");
        QCOMPARE(runFilePath(QString(), name), QString());
        QVERIFY(!writeRunFile(QString(), name, QStringLiteral("x")));
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString missing = dir.filePath(QStringLiteral("no-such-folder"));
        QVERIFY(!writeRunFile(missing, name, QStringLiteral("x")));
        QCOMPARE(readRunFile(missing, name), QString());
    }

    // --- run places ------------------------------------------------------

    void aRunsPlacesLieUnderTheDataDirectory()
    {
        const RunPlaces places =
                runPlacesUnder(QStringLiteral("/data/app"), QStringLiteral("20261203-160000"));
        QCOMPARE(places.profileDir, QStringLiteral("/data/app/test-profile"));
        QCOMPARE(places.runDir, QStringLiteral("/data/app/integration-runs/20261203-160000"));
        // The profile is never the data directory itself, the run folder
        // never the profile.
        QVERIFY(places.profileDir != QStringLiteral("/data/app"));
        QVERIFY(places.runDir != places.profileDir);
    }

    void aRunsPlacesAreCleanPaths()
    {
        const RunPlaces places =
                runPlacesUnder(QStringLiteral("/data//app/"), QStringLiteral("run-1"));
        QCOMPARE(places.profileDir, QStringLiteral("/data/app/test-profile"));
        QCOMPARE(places.runDir, QStringLiteral("/data/app/integration-runs/run-1"));
    }

    void withoutADataDirectoryARunHasNoPlaces()
    {
        const RunPlaces places = runPlacesUnder(QString(), QStringLiteral("run-1"));
        QCOMPARE(places.profileDir, QString());
        QCOMPARE(places.runDir, QString());
    }

    void aRunFolderNeedsARunIdThatIsAPlainFileName_data()
    {
        QTest::addColumn<QString>("runId");
        QTest::newRow("empty") << QString();
        QTest::newRow("up") << QStringLiteral("../outside");
        QTest::newRow("folder") << QStringLiteral("a/b");
        QTest::newRow("hidden") << QStringLiteral(".hidden");
    }

    void aRunFolderNeedsARunIdThatIsAPlainFileName()
    {
        QFETCH(QString, runId);
        const RunPlaces places = runPlacesUnder(QStringLiteral("/data/app"), runId);
        QCOMPARE(places.profileDir, QStringLiteral("/data/app/test-profile"));
        QCOMPARE(places.runDir, QString());
    }

    void anAnswerOfDigitsIsReadWithoutItsWhitespace_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<QString>("code");
        QTest::newRow("plain") << QStringLiteral("123456") << QStringLiteral("123456");
        QTest::newRow("line break") << QStringLiteral("123456\n") << QStringLiteral("123456");
        QTest::newRow("spaced") << QStringLiteral("123 456") << QStringLiteral("123456");
        QTest::newRow("spaced all over")
                << QStringLiteral(" 1 2\t3 4 5 6 \r\n") << QStringLiteral("123456");
        QTest::newRow("leading zeros") << QStringLiteral("000001") << QStringLiteral("000001");
        QTest::newRow("five digits") << QStringLiteral("12345") << QString();
        QTest::newRow("seven digits") << QStringLiteral("1234567") << QString();
        QTest::newRow("a letter") << QStringLiteral("12345a") << QString();
        QTest::newRow("a dash") << QStringLiteral("123-456") << QString();
        QTest::newRow("other digits")
                << QStringLiteral("\u0661\u0662\u0663\u0664\u0665\u0666") << QString();
        QTest::newRow("empty") << QString() << QString();
        QTest::newRow("only spaces") << QStringLiteral("   ") << QString();
    }

    void anAnswerOfDigitsIsReadWithoutItsWhitespace()
    {
        QFETCH(QString, text);
        QFETCH(QString, code);
        QCOMPARE(digitsOfAnswer(text, 6), code);
    }

    void aLongRunFileIsReadOnlyToItsLimit()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString name = QStringLiteral("answer");
        QVERIFY(writeRunFile(dir.path(), name, QString(10000, QLatin1Char('7'))));
        QCOMPARE(readRunFile(dir.path(), name).size(), runFileReadLimit);
    }

    void noClickLeavesTheImageUntouched()
    {
        QImage image(50, 50, QImage::Format_RGB32);
        image.fill(Qt::green);
        const QImage before = image.copy();
        paintClickMarks(image, {}, 2.0);
        QCOMPARE(image, before);
    }

    // The desktop's default; the iPhone's source is not built here.
    void aRunIsOffscreenUnlessThePlatformIsNamed()
    {
        const QByteArray before = qgetenv("QT_QPA_PLATFORM");
        qunsetenv("QT_QPA_PLATFORM");
        applyRunDefaults();
        QCOMPARE(qgetenv("QT_QPA_PLATFORM"), QByteArray("offscreen"));
        qputenv("QT_QPA_PLATFORM", "minimal");
        applyRunDefaults();
        QCOMPARE(qgetenv("QT_QPA_PLATFORM"), QByteArray("minimal"));
        qputenv("QT_QPA_PLATFORM", before);
    }
};

QTEST_GUILESS_MAIN(QuickUiTestTest)

#include "tst_quickuitest.moc"
