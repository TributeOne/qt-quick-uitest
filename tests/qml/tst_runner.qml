// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QuickUiTest
import QuickUiTestTests

// The runner on a small window of the test's own: what a run records for
// passing, failing, skipped and not-ready scenarios, for QML warnings and
// timeouts, and where the click mark lands.
Item {
    id: root

    width: 200
    height: 100

    // The "app": a button that counts, a text field, and a button whose
    // handler reads a property of null (a TypeError the engine reports as
    // a warning).
    Component {
        id: appComponent

        Window {
            id: app

            property int presses: 0
            property QtObject missing: null
            property string shown: ""

            width: 320
            height: 200
            color: "#103050"

            Rectangle {
                objectName: "button"
                x: 40
                y: 30
                width: 120
                height: 40
                color: "#808890"

                MouseArea {
                    anchors.fill: parent
                    onClicked: app.presses += 1
                }
            }

            TextInput {
                objectName: "field"
                x: 40
                y: 100
                width: 200
                height: 30
                color: "white"
            }

            Rectangle {
                objectName: "breaker"
                x: 200
                y: 30
                width: 60
                height: 40
                color: "#604040"

                MouseArea {
                    anchors.fill: parent
                    onClicked: app.shown = app.missing.objectName
                }
            }

            Rectangle {
                objectName: "hidden"
                visible: false
                width: 10
                height: 10
            }

            // Two items of one name, as a page under another one has
            // them: the first inside a hidden parent, the second showing.
            Item {
                visible: false

                Rectangle {
                    objectName: "twin"
                    x: 270
                    y: 100
                    width: 30
                    height: 30
                }
            }

            Rectangle {
                objectName: "twin"
                x: 270
                y: 100
                width: 30
                height: 30
                color: "#406040"

                MouseArea {
                    anchors.fill: parent
                    onClicked: app.twinPresses += 1
                }
            }

            // Follows the pointer that drags it.
            Rectangle {
                id: card

                objectName: "card"
                x: 5
                y: 5
                width: 30
                height: 20
                color: "#806030"

                DragHandler {
                    target: card
                    yAxis.enabled: false
                    dragThreshold: 0
                }
            }

            // What a pointer does on it goes to root.moves: where it is,
            // how fast it moves and whether it is a finger.
            Rectangle {
                objectName: "pad"
                x: 10
                y: 145
                width: 300
                height: 50
                color: "#305040"

                PointHandler {
                    acceptedDevices: PointerDevice.AllDevices
                    onActiveChanged: root.moves.push(active ? "down" : "up")
                    onPointChanged: {
                        if (active)
                            root.moves.push({
                                x: Math.round(point.position.x),
                                y: Math.round(point.position.y),
                                speed: Math.round(point.velocity.x),
                                finger: point.device.type === PointerDevice.TouchScreen
                            });
                    }
                }
            }

            property int twinPresses: 0

            Component.onDestruction: root.appsDestroyed += 1
        }
    }

    // How many windows of appComponent were destroyed.
    property int appsDestroyed: 0

    // What the scenarios below did, in order.
    property var trail: []
    // What the pad of the app heard, in order.
    property var moves: []

    // The positions among moves, without "down" and "up".
    function positions(): var {
        return moves.filter(move => typeof move !== "string");
    }
    // What notReadyFact answers.
    property string notReady: ""

    UiScenario {
        id: first

        name: "first"
        needsReady: false
        run: ctx => {
            ctx.step("Window Shows", () => {
                root.trail.push("first");
                ctx.note("a fact");
            });
            ctx.step("quiet", () => {}, {
                screenshot: false
            });
            ctx.skip("not-here", "no such thing on this machine");
        }
    }

    UiScenario {
        id: failing

        name: "failing"
        run: ctx => {
            ctx.step("before", () => root.trail.push("failing/before"));
            ctx.step("breaks", () => ctx.check(false, "the sky is green"));
            ctx.step("after", () => root.trail.push("failing/after"));
        }
        cleanup: ctx => root.trail.push("failing/cleanup")
    }

    UiScenario {
        id: needed

        name: "needed"
        required: true
        run: ctx => {
            ctx.step("breaks", () => ctx.equal(1 + 1, 3, "the sum"));
        }
    }

    UiScenario {
        id: mutator

        name: "mutator"
        mutating: true
        run: ctx => {
            ctx.step("writes", () => root.trail.push("mutator"));
        }
    }

    UiScenario {
        id: last

        name: "last"
        run: ctx => {
            ctx.step("runs", () => root.trail.push("last"));
        }
    }

    UiScenario {
        id: special

        name: "special"
        onlyWhenNamed: true
        run: ctx => {
            ctx.step("runs", () => root.trail.push("special"));
        }
    }

    UiScenario {
        id: outside

        name: "outside"
        run: ctx => {
            throw new Error("thrown between steps");
        }
    }

    UiScenario {
        id: warns

        name: "warns"
        run: ctx => {
            ctx.step("press", () => ctx.click("breaker"));
            ctx.step("after", () => root.trail.push("warns/after"));
        }
    }

    UiScenario {
        id: waits

        name: "waits"
        run: ctx => {
            ctx.step("found", () => {
                ctx.waitFound("button");
                ctx.waitGone("hidden", 200);
                ctx.waitGone("no-such-item", 200);
                ctx.waitFor(20);
                ctx.equal(ctx.findOrNull("no-such-item"), null, "a missing item");
                ctx.equal(ctx.findAll("button").length, 1, "the buttons");
            });
            ctx.step("never", () => ctx.waitUntil(() => false, "the moon risen", 120));
        }
    }

    UiScenario {
        id: missingItem

        name: "missing-item"
        run: ctx => {
            ctx.step("find", () => ctx.find("no-such-item"));
        }
    }

    UiScenario {
        id: clicks

        name: "clicks"
        run: ctx => {
            ctx.step("press", () => {
                ctx.click("button");
                ctx.equal(ctx.window.presses, 1, "the presses");
            });
            ctx.step("corner", () => {
                ctx.click(ctx.find("button"), 10, 5);
                ctx.equal(ctx.window.presses, 2, "the presses");
            });
            ctx.step("nothing", () => {});
        }
    }

    UiScenario {
        id: types

        name: "types"
        run: ctx => {
            ctx.step("type", () => {
                const field = ctx.find("field");
                ctx.click(field);
                ctx.waitUntil(() => field.activeFocus, "the field focused", 2000);
                ctx.type("Scenario 1@x");
                ctx.equal(field.text, "Scenario 1@x", "the text");
                ctx.key(Qt.Key_Backspace);
                ctx.equal(field.text, "Scenario 1@", "the text after backspace");
                ctx.keySequence(StandardKey.SelectAll);
                ctx.type("z");
                ctx.equal(field.text, "z", "the text typed over the selection");
            });
        }
    }

    UiScenario {
        id: twins

        name: "twins"
        run: ctx => {
            ctx.step("visible-one", () => {
                const twin = ctx.waitFound("twin", 500);
                ctx.check(twin.visible, "the twin found is the one that shows");
                ctx.check(ctx.shows("twin"), "the name shows");
                ctx.equal(ctx.find("twin"), twin, "find gives the same item");
                ctx.click("twin");
                ctx.equal(ctx.window.twinPresses, 1, "the presses of the twin");
                ctx.equal(ctx.findAll("twin").length, 2, "every twin");
                ctx.check(ctx.find("hidden") !== null, "a name with hidden items only is still found");
                ctx.check(!ctx.shows("hidden"), "and does not show");
            });
        }
    }

    UiScenario {
        id: blocksLog

        name: "blocks-log"
        run: ctx => {
            ctx.step("block", () => ctx.check(RunProbe.blockFile(runner.outputDir + "/steps.jsonl"), "the log blocked"));
            ctx.step("later", () => root.trail.push("later"));
        }
    }

    UiScenario {
        id: blocksSummary

        name: "blocks-summary"
        run: ctx => {
            ctx.step("block", () => ctx.check(RunProbe.blockFile(runner.outputDir + "/summary.json"), "the summary blocked"));
        }
    }

    UiScenario {
        id: pictureless

        name: "pictureless"
        run: ctx => {
            ctx.step("blocked", () => {
                ctx.click("button");
                ctx.check(RunProbe.blockFile(runner.outputDir + "/02-pictureless-blocked.png"), "the picture blocked");
            });
            ctx.step("after", () => {});
        }
    }

    UiScenario {
        id: quietClick

        name: "quiet-click"
        run: ctx => {
            ctx.step("press", () => ctx.click("button"), {
                screenshot: false
            });
        }
    }

    UiScenario {
        id: lateClick

        name: "late-click"
        run: ctx => {
            ctx.step("before", () => {});
            ctx.click("button");
        }
    }

    UiScenario {
        id: looks

        name: "looks"
        run: ctx => {
            ctx.step("look", () => {});
        }
    }

    UiScenario {
        id: strayWarns

        name: "stray-warns"
        run: ctx => {
            ctx.click("breaker");
            ctx.waitFor(20);
            ctx.step("after", () => root.trail.push("stray-warns/after"));
        }
    }

    UiScenario {
        id: badCleanup

        name: "bad-cleanup"
        run: ctx => {
            ctx.step("runs", () => root.trail.push("bad-cleanup"));
        }
        cleanup: ctx => ctx.check(false, "the cleanup broke")
    }

    UiScenario {
        id: selfDestroys

        name: "self-destroys"
        run: ctx => {
            ctx.step("gone", () => {
                ctx.window.destroy();
                ctx.waitFor(100);
            });
        }
    }

    UiScenario {
        id: timeouts

        name: "timeouts"
        // Which timeout value the step hands to waitUntil.
        property var value: null
        property int polls: 0
        run: ctx => {
            ctx.step("wait", () => ctx.waitUntil(() => ++timeouts.polls > 1000000, "the count reached", timeouts.value));
        }
    }

    UiScenario {
        id: nullTimeoutPasses

        name: "null-timeout"
        property int polls: 0
        run: ctx => {
            ctx.step("wait", () => ctx.waitUntil(() => ++nullTimeoutPasses.polls >= 3, "three polls", null));
        }
    }

    UiScenario {
        id: readsContentSize

        name: "content-size"
        run: ctx => {
            ctx.step("read", () => root.trail.push(ctx.window.contentItem.width + " x " + ctx.window.contentItem.height));
        }
    }

    // An "app" whose window has a header: its content is lower than the
    // window, and a bar lies at the content's bottom.
    Component {
        id: headedAppComponent

        ApplicationWindow {
            width: 320
            height: 200

            header: Rectangle {
                height: 40
                color: "#404850"
            }

            Rectangle {
                objectName: "bottomBar"
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 20
                color: "#808890"
            }
        }
    }

    UiScenario {
        id: readsBottomBar

        name: "bottom-bar"
        run: ctx => {
            ctx.step("read", () => {
                const bar = ctx.find("bottomBar");
                root.trail.push("content " + ctx.window.contentItem.height + ", bar ends at " + bar.mapToItem(null, 0, bar.height).y);
            });
        }
    }

    UiScenario {
        id: dragsWithTheMouse

        name: "mouse-drag"
        run: ctx => {
            ctx.step("drag", () => ctx.drag("pad", 20, 25, 220, 25, {
                    steps: 5,
                    duration: 200,
                    touch: false
                }));
        }
    }

    UiScenario {
        id: dragsWithAFinger

        name: "finger-drag"
        run: ctx => {
            ctx.step("drag", () => ctx.drag("pad", 20, 25, 220, 25, {
                    steps: 5,
                    duration: 200,
                    touch: true
                }));
        }
    }

    UiScenario {
        id: dragsAsTheRunnerSays

        name: "plain-drag"
        run: ctx => {
            ctx.step("drag", () => ctx.drag("pad", 20, 25, 120, 25));
        }
    }

    UiScenario {
        id: dragsWhatFollows

        property bool finger: false

        name: "follows"
        run: ctx => {
            ctx.step("drag", () => ctx.drag("card", 5, 10, 65, 10, {
                    touch: dragsWhatFollows.finger
                }));
            ctx.step("read", () => root.trail.push(ctx.find("card").x));
        }
    }

    UiScenario {
        id: taps

        name: "taps"
        run: ctx => {
            ctx.step("tap", () => ctx.tap("pad"));
        }
    }

    UiScenario {
        id: tapsWhatIsHidden

        name: "taps-hidden"
        run: ctx => {
            ctx.step("tap", () => ctx.tap("hidden"));
        }
    }

    ScenarioRunner {
        id: runner

        name: "ScenarioRunner"
        when: windowShown

        runId: "run-7"
        target: "b"
        windowWidth: 320
        windowHeight: 200
        startApp: () => appComponent.createObject(root)
        notReadyFact: () => root.notReady

        // The steps of the last run, parsed.
        function steps(): var {
            const text = RunProbe.read(outputDir + "/steps.jsonl");
            const lines = text.split("\n").filter(line => line.length > 0);
            return lines.map(line => JSON.parse(line));
        }

        function summary(): var {
            return JSON.parse(RunProbe.read(outputDir + "/summary.json"));
        }

        // "scenario/step status" per record.
        function outline(): var {
            return steps().map(record => record.scenario + "/" + record.step + " " + record.status);
        }

        function stepOf(scenario: string, step: string): var {
            const found = steps().filter(record => record.scenario === scenario && record.step === step);
            compare(found.length, 1, scenario + "/" + step + " is recorded once");
            return found[0];
        }

        function run(list: var): string {
            scenarios = list;
            return runScenarios();
        }

        function init() {
            root.trail = [];
            root.notReady = "";
            appSettled = null;
            closeApp = null;
            mutationRefusal = null;
            launchTimeout = 60000;
            waitTimeout = 20000;
            outputMarker = "";
            resultMarker = "";
            root.appsDestroyed = 0;
            root.moves = [];
            touchInput = false;
            notReadyFact = () => root.notReady;
            outputDir = RunProbe.newRunFolder();
            scenarioNames = "";
            mutationsAllowed = true;
            target = "b";
            startApp = () => appComponent.createObject(root);
        }

        function test_a_passing_run_records_steps_pictures_and_a_summary() {
            compare(run([first, last]), "passed");
            compare(result, "passed");
            compare(resultMessage, "");
            compare(root.trail, ["first", "last"]);
            compare(outline(), ["start/launch ok", "first/Window Shows ok", "first/quiet ok", "first/not-here skipped", "last/runs ok"]);
            const records = steps();
            compare(records.map(record => record.index), [1, 2, 3, 4, 5]);
            compare(Object.keys(records[1]), ["index", "scenario", "step", "status", "note", "screenshot", "ms"]);
            compare(records[0].screenshot, null);
            verify(records[0].note.indexOf("320 x 200") === 0, records[0].note);
            compare(records[1].note, "a fact");
            compare(records[1].screenshot, "02-first-window-shows.png");
            compare(records[2].screenshot, null);
            compare(records[3].note, "no such thing on this machine");
            compare(records[3].screenshot, null);
            compare(records[4].screenshot, "05-last-runs.png");
            compare(RunProbe.pictures(outputDir), ["02-first-window-shows.png", "05-last-runs.png"]);
            const picture = outputDir + "/02-first-window-shows.png";
            const ratio = RunProbe.imageWidth(picture) / 320;
            verify(ratio >= 1, "the picture is the window");
            compare(RunProbe.imageHeight(picture), 200 * ratio);

            const end = summary();
            compare(Object.keys(end), ["runId", "target", "result", "steps", "failed", "skipped", "ms", "startedAt"]);
            compare(end.runId, "run-7");
            compare(end.target, "b");
            compare(end.result, "passed");
            compare(end.steps, 5);
            compare(end.failed, 0);
            compare(end.skipped, 1);
            verify(end.ms >= 0);
            verify(!isNaN(Date.parse(end.startedAt)), end.startedAt);
            compare(appWindow, null);
        }

        function test_a_failed_step_fails_its_scenario_and_the_next_scenario_runs() {
            compare(run([failing, last]), "failed");
            compare(root.trail, ["failing/before", "failing/cleanup", "last"]);
            compare(outline(), ["start/launch ok", "failing/before ok", "failing/breaks failed", "failing/cleanup ok", "last/runs ok"]);
            const broken = stepOf("failing", "breaks");
            compare(broken.note, "CheckFailed: the sky is green");
            compare(broken.screenshot, "03-failing-breaks.png");
            verify(RunProbe.exists(outputDir + "/03-failing-breaks.png"));
            compare(summary().result, "failed");
            compare(summary().failed, 1);
            verify(resultMessage.indexOf("1 of 5 steps failed (first: failing/breaks); see ") === 0, resultMessage);
        }

        function test_a_failed_required_scenario_skips_the_rest() {
            compare(run([needed, mutator, last]), "failed");
            compare(root.trail, []);
            compare(outline(), ["start/launch ok", "needed/breaks failed", "mutator/scenario skipped", "last/scenario skipped"]);
            compare(stepOf("needed", "breaks").note, "CheckFailed: the sum: expected 3, got 2");
            compare(stepOf("mutator", "scenario").note, "the required scenario needed failed");
            compare(stepOf("last", "scenario").note, "the required scenario needed failed");
            compare(summary().skipped, 2);
        }

        function test_a_mutating_scenario_is_skipped_on_a_read_only_target() {
            mutationsAllowed = false;
            target = "shared";
            compare(run([first, mutator, last]), "passed");
            compare(root.trail, ["first", "last"]);
            const skipped = stepOf("mutator", "scenario");
            compare(skipped.status, "skipped");
            compare(skipped.note, "mutating; not on shared");
            compare(summary().target, "shared");
        }

        function test_names_select_scenarios_in_the_order_of_the_list() {
            scenarioNames = " special , first ";
            compare(run([first, last, special]), "passed");
            compare(root.trail, ["first", "special"]);
        }

        function test_an_only_when_named_scenario_stays_out_of_a_run_of_all() {
            compare(run([first, special, last]), "passed");
            compare(root.trail, ["first", "last"]);
        }

        function test_an_unknown_name_fails_the_run_before_the_app_starts() {
            scenarioNames = "first,nope";
            scenarioNamesSource = "APP_SCENARIOS";
            let started = 0;
            startApp = () => {
                ++started;
                return appComponent.createObject(root);
            };
            compare(run([first, last]), "failed");
            compare(started, 0);
            compare(outline(), ["harness/run failed"]);
            compare(stepOf("harness", "run").note, "UnknownScenarios: APP_SCENARIOS names unknown scenarios: nope. Known: first, last.");
            compare(summary().result, "failed");
        }

        function test_an_error_between_steps_is_recorded_as_the_scenario() {
            compare(run([outside, last]), "failed");
            compare(outline(), ["start/launch ok", "outside/scenario failed", "last/runs ok"]);
            const record = stepOf("outside", "scenario");
            compare(record.note, "Error: thrown between steps");
            compare(record.screenshot, "02-outside-scenario.png");
        }

        function test_not_ready_ends_the_run_before_the_first_scenario_that_needs_ready() {
            root.notReady = "not ready: the start page shows";
            compare(run([first, last, mutator]), "not-ready");
            compare(root.trail, ["first"]);
            compare(outline(), ["start/launch ok", "first/Window Shows ok", "first/quiet ok", "first/not-here skipped", "start/not-ready failed"]);
            const record = stepOf("start", "not-ready");
            compare(record.note, "not ready: the start page shows");
            compare(record.screenshot, "05-start-not-ready.png");
            compare(summary().result, "not-ready");
            compare(resultMessage, "The app is not ready (not ready: the start page shows)");
        }

        function test_not_ready_is_found_also_when_no_scenario_needs_ready() {
            root.notReady = "not ready";
            compare(run([first]), "not-ready");
            compare(root.trail, ["first"]);
            compare(stepOf("start", "not-ready").status, "failed");
        }

        function test_a_ready_app_runs_every_scenario() {
            let asked = 0;
            notReadyFact = () => {
                ++asked;
                return "";
            };
            compare(run([first, last, mutator]), "passed");
            compare(asked, 1);
            compare(root.trail, ["first", "last", "mutator"]);
            notReadyFact = () => root.notReady;
        }

        function test_not_ready_is_asked_only_once_the_app_has_settled() {
            let settledAsked = 0;
            appSettled = () => {
                ++settledAsked;
                return settledAsked >= 4;
            };
            notReadyFact = () => {
                root.trail.push("asked after " + settledAsked);
                return "";
            };
            compare(run([last]), "passed");
            compare(root.trail, ["asked after 4", "last"]);
            compare(outline(), ["start/launch ok", "last/runs ok"]);
        }

        function test_a_not_ready_app_is_found_once_it_is_ready() {
            let settledAsked = 0;
            appSettled = () => {
                ++settledAsked;
                return settledAsked >= 3;
            };
            notReadyFact = () => settledAsked >= 3 ? "not ready" : "";
            compare(run([last]), "not-ready");
            compare(root.trail, []);
            compare(outline(), ["start/launch ok", "start/not-ready failed"]);
        }

        function test_an_app_that_never_settles_fails_the_run_before_the_question() {
            launchTimeout = 200;
            appSettled = () => false;
            notReadyFact = () => {
                root.trail.push("asked");
                return "";
            };
            compare(run([last]), "failed");
            compare(root.trail, []);
            compare(outline(), ["start/launch ok", "start/settled failed"]);
            const record = stepOf("start", "settled");
            compare(record.note, "AppNotSettled: The app did not settle within 200 ms");
            compare(record.screenshot, "02-start-settled.png");
            compare(summary().result, "failed");
        }

        function test_a_run_without_a_scenario_that_needs_ready_waits_until_settled_at_its_end() {
            let settledAsked = 0;
            appSettled = () => {
                ++settledAsked;
                return settledAsked >= 3;
            };
            notReadyFact = () => {
                root.trail.push("asked after " + settledAsked);
                return "";
            };
            compare(run([first]), "passed");
            compare(root.trail, ["first", "asked after 3"]);
        }

        function test_a_name_on_a_hidden_and_a_visible_item_finds_the_visible_one() {
            compare(run([twins]), "passed", resultMessage);
        }

        function test_a_step_log_that_cannot_be_written_fails_the_run() {
            outputMarker = "OUT";
            resultMarker = "RES";
            compare(run([blocksLog]), "failed");
            compare(root.trail, ["later"]);
            compare(summary().result, "failed");
            compare(recorder.markerLines(), ["OUT=" + recorder.outputDir(), "RES=failed"]);
            verify(resultMessage.indexOf("could not be written") >= 0, resultMessage);
        }

        function test_a_summary_that_cannot_be_written_fails_the_run() {
            resultMarker = "RES";
            compare(run([blocksSummary]), "failed");
            compare(outline(), ["start/launch ok", "blocks-summary/block ok"]);
            compare(recorder.markerLines(), ["RES=failed"]);
            verify(resultMessage.indexOf("could not be written") >= 0, resultMessage);
        }

        function test_the_marker_lines_name_the_folder_and_the_result() {
            outputMarker = "OUT";
            resultMarker = "RES";
            compare(run([first]), "passed");
            compare(recorder.markerLines(), ["OUT=" + recorder.outputDir(), "RES=passed"]);
            // A run that cannot begin prints the result alone.
            compare(run([first]), "failed");
            compare(recorder.markerLines(), ["RES=failed"]);
            // No marker name, no line.
            outputDir = RunProbe.newRunFolder();
            outputMarker = "";
            resultMarker = "";
            compare(run([first]), "passed");
            compare(recorder.markerLines(), []);
        }

        function test_a_picture_that_cannot_be_saved_is_a_note_on_the_steps_one_line() {
            compare(run([pictureless]), "passed", resultMessage);
            compare(outline(), ["start/launch ok", "pictureless/blocked ok", "pictureless/after ok"]);
            const record = stepOf("pictureless", "blocked");
            compare(record.screenshot, null);
            compare(record.note, "no screenshot (the file could not be written)");
            compare(RunProbe.pictures(outputDir), ["03-pictureless-after.png"]);
            // The click of the step without a picture marks no later one.
            const after = outputDir + "/03-pictureless-after.png";
            const ratio = RunProbe.imageWidth(after) / 320;
            verify(!RunProbe.isMarkRed(after, (100 + 17) * ratio, 50 * ratio), "no mark of the earlier step");
        }

        function test_a_click_of_a_step_without_a_picture_marks_no_later_picture() {
            compare(run([quietClick, looks]), "passed");
            const look = outputDir + "/" + stepOf("looks", "look").screenshot;
            const ratio = RunProbe.imageWidth(look) / 320;
            verify(!RunProbe.isMarkRed(look, (100 + 17) * ratio, 50 * ratio), "no mark from the scenario before");
        }

        function test_a_click_after_a_scenarios_last_step_marks_no_picture_of_the_next_scenario() {
            compare(run([lateClick, looks]), "passed");
            const look = outputDir + "/" + stepOf("looks", "look").screenshot;
            const ratio = RunProbe.imageWidth(look) / 320;
            verify(!RunProbe.isMarkRed(look, (100 + 17) * ratio, 50 * ratio), "no mark from the scenario before");
        }

        function test_a_qml_warning_outside_any_step_fails_the_run() {
            compare(run([strayWarns]), "failed");
            compare(root.trail, ["stray-warns/after"]);
            compare(outline(), ["start/launch ok", "stray-warns/after ok", "harness/qml-warning failed"]);
            const record = stepOf("harness", "qml-warning");
            verify(record.note.indexOf("QmlWarning: tst_runner.qml:") === 0, record.note);
        }

        function test_a_failing_cleanup_fails_its_scenario_and_the_next_scenario_runs() {
            compare(run([badCleanup, last]), "failed");
            compare(root.trail, ["bad-cleanup", "last"]);
            compare(outline(), ["start/launch ok", "bad-cleanup/runs ok", "bad-cleanup/cleanup failed", "last/runs ok"]);
            compare(stepOf("bad-cleanup", "cleanup").note, "CheckFailed: the cleanup broke");
        }

        function test_close_app_is_called_with_the_window_before_it_goes() {
            let seen = "";
            closeApp = window => {
                seen = window.presses + " presses";
                root.trail.push("closed");
            };
            compare(run([first]), "passed");
            compare(root.trail, ["first", "closed"]);
            compare(seen, "0 presses");
            tryCompare(root, "appsDestroyed", 1, 2000);
        }

        function test_a_throwing_close_app_fails_the_run_and_the_window_still_goes() {
            closeApp = window => {
                throw new Error("the pages would not go");
            };
            compare(run([first]), "failed");
            compare(outline(), ["start/launch ok", "first/Window Shows ok", "first/quiet ok", "first/not-here skipped", "harness/close failed"]);
            compare(stepOf("harness", "close").note, "Error: the pages would not go");
            compare(appWindow, null);
            tryCompare(root, "appsDestroyed", 1, 2000);
            verify(root.Window.window.visible, "the test's own window shows again");
        }

        function test_an_app_that_destroyed_its_window_leaves_the_tests_window_showing() {
            compare(run([selfDestroys]), "passed", resultMessage);
            compare(appWindow, null);
            verify(root.Window.window.visible, "the test's own window shows again");
        }

        function test_a_window_nobody_created_dynamically_is_hidden_not_destroyed() {
            // A window owned by C++: destroy() throws for it.
            const owned = appComponent.createObject(root);
            RunProbe.ownByCpp(owned);
            let refused = false;
            try {
                owned.destroy();
            } catch (error) {
                refused = true;
            }
            verify(refused, "destroy() refuses the window the test uses");
            startApp = () => owned;
            compare(run([first]), "passed", resultMessage);
            compare(outline(), ["start/launch ok", "first/Window Shows ok", "first/quiet ok", "first/not-here skipped"]);
            compare(owned.visible, false);
            compare(appWindow, null);
            compare(root.appsDestroyed, 0);
            RunProbe.deleteLater(owned);
            tryCompare(root, "appsDestroyed", 1, 2000);
        }

        function test_a_timeout_that_is_no_number_selects_the_default_data() {
            return [
                {
                    tag: "null",
                    value: null
                },
                {
                    tag: "NaN",
                    value: NaN
                },
                {
                    tag: "a string",
                    value: "soon"
                },
                {
                    tag: "negative",
                    value: -5
                },
                {
                    tag: "undefined",
                    value: undefined
                }
            ];
        }

        function test_a_timeout_that_is_no_number_selects_the_default(data) {
            waitTimeout = 150;
            timeouts.value = data.value;
            timeouts.polls = 0;
            compare(run([timeouts]), "failed");
            compare(stepOf("timeouts", "wait").note, "WaitTimeout: Not the count reached after 150 ms");
            verify(timeouts.polls > 1, "the condition was polled more than once: " + timeouts.polls);
        }

        function test_a_null_timeout_waits_for_the_condition() {
            nullTimeoutPasses.polls = 0;
            compare(run([nullTimeoutPasses]), "passed", resultMessage);
        }

        function test_a_zero_timeout_checks_once() {
            timeouts.value = 0;
            timeouts.polls = 0;
            compare(run([timeouts]), "failed");
            compare(stepOf("timeouts", "wait").note, "WaitTimeout: Not the count reached after 0 ms");
            compare(timeouts.polls, 1);
        }

        function test_a_run_without_any_scenario_fails() {
            compare(run([]), "failed");
            compare(outline(), ["harness/run failed"]);
            compare(stepOf("harness", "run").note, "NoScenarios: No scenario ran: none is defined or selected");
            // A scenario that runs only when named is not selected by a run of
            // all scenarios.
            outputDir = RunProbe.newRunFolder();
            compare(run([special]), "failed");
            compare(outline(), ["harness/run failed"]);
        }

        function test_selected_scenarios_that_are_all_skipped_as_mutating_still_pass() {
            mutationsAllowed = false;
            target = "shared";
            compare(run([mutator]), "passed");
            compare(outline(), ["start/launch ok", "mutator/scenario skipped"]);
        }

        function test_a_refused_mutation_fails_the_mutating_scenario_without_running_it() {
            let asked = 0;
            mutationRefusal = () => {
                ++asked;
                return "refusing to write there";
            };
            compare(run([first, mutator, last]), "failed");
            compare(root.trail, ["first", "last"]);
            compare(outline(), ["start/launch ok", "first/Window Shows ok", "first/quiet ok", "first/not-here skipped", "mutator/scenario failed", "last/runs ok"]);
            compare(stepOf("mutator", "scenario").note, "MutationRefused: refusing to write there");
            compare(asked, 1);
        }

        function test_no_refusal_lets_the_mutating_scenario_run_and_a_read_only_target_is_not_asked() {
            let asked = 0;
            mutationRefusal = () => {
                ++asked;
                return "";
            };
            compare(run([mutator]), "passed");
            compare(root.trail, ["mutator"]);
            compare(asked, 1);
            outputDir = RunProbe.newRunFolder();
            mutationsAllowed = false;
            compare(run([mutator]), "passed");
            compare(asked, 1);
        }

        function test_the_log_line_of_an_error_is_shortened_and_redacted_like_its_note() {
            const error = new Error("GET failed with Authorization: Bearer abc.def and token=xyz123 " + "y".repeat(400));
            error.name = "Refused";
            const text = logTextOf(error);
            verify(text.indexOf("Refused: GET failed") === 0, text);
            verify(text.indexOf("abc.def") < 0, text);
            verify(text.indexOf("xyz123") < 0, text);
            verify(text.indexOf(noteOfError(error)) === 0, "the line starts with the note");
        }

        function test_a_qml_warning_during_a_step_fails_it_with_the_warning() {
            compare(run([warns, last]), "failed");
            compare(root.trail, ["last"]);
            compare(outline(), ["start/launch ok", "warns/press failed", "last/runs ok"]);
            const record = stepOf("warns", "press");
            verify(record.note.indexOf("QmlWarning: tst_runner.qml:") === 0, record.note);
            verify(record.note.indexOf("TypeError") > 0, record.note);
            verify(record.note.indexOf("/") < 0, "no folder in the note: " + record.note);
            verify(record.screenshot !== null);
        }

        function test_a_wait_that_runs_out_names_what_it_waited_for() {
            compare(run([waits]), "failed");
            compare(outline(), ["start/launch ok", "waits/found ok", "waits/never failed"]);
            const record = stepOf("waits", "never");
            compare(record.note, "WaitTimeout: Not the moon risen after 120 ms");
            verify(record.ms >= 120, "the step took the wait: " + record.ms);
        }

        function test_a_missing_item_fails_the_step_by_name() {
            compare(run([missingItem]), "failed");
            compare(stepOf("missing-item", "find").note, "NotFound: No item named no-such-item");
        }

        function test_a_click_is_marked_on_the_next_picture_only() {
            compare(run([clicks]), "passed");
            const press = outputDir + "/" + stepOf("clicks", "press").screenshot;
            const corner = outputDir + "/" + stepOf("clicks", "corner").screenshot;
            const nothing = outputDir + "/" + stepOf("clicks", "nothing").screenshot;
            const ratio = RunProbe.imageWidth(press) / 320;
            // The button is at (40, 30) and 120 x 40: its center is
            // (100, 50). The mark's arms reach from 5 to 20 units off the
            // click.
            verify(RunProbe.isMarkRed(press, (100 + 17) * ratio, 50 * ratio), "right arm at the center click");
            verify(RunProbe.isMarkRed(press, (100 - 17) * ratio, 50 * ratio), "left arm at the center click");
            verify(RunProbe.isMarkRed(press, 100 * ratio, (50 + 17) * ratio), "lower arm at the center click");
            verify(RunProbe.isMarkRed(press, 100 * ratio, (50 - 17) * ratio), "upper arm at the center click");
            verify(!RunProbe.isMarkRed(press, 100 * ratio, 50 * ratio), "the clicked pixel stays");
            verify(!RunProbe.isMarkRed(press, (50 + 17) * ratio, 35 * ratio), "no mark at the later click yet");
            // The second click was at (10, 5) of the button: (50, 35).
            verify(RunProbe.isMarkRed(corner, (50 + 17) * ratio, 35 * ratio), "right arm at the corner click");
            verify(RunProbe.isMarkRed(corner, 50 * ratio, (35 + 17) * ratio), "lower arm at the corner click");
            verify(!RunProbe.isMarkRed(corner, (100 + 17) * ratio, 50 * ratio), "the earlier click is gone");
            // No click, no mark.
            verify(!RunProbe.isMarkRed(nothing, (50 + 17) * ratio, 35 * ratio), "a picture without a click has no mark");
        }

        // 200 units in 200 ms are 1000 units a second. A drag whose moves
        // all carried one time would show a speed far beyond that, a jump
        // in one move no speed at all.
        function checkDrag(finger: bool) {
            const positions = root.positions();
            compare(root.moves[0], "down");
            compare(root.moves[root.moves.length - 1], "up");
            compare(positions.map(move => move.x), [20, 60, 100, 140, 180, 220]);
            verify(positions.every(move => move.y === 25), "the drag stays on its line");
            verify(positions.every(move => move.finger === finger), finger ? "a finger moved" : "the mouse moved");
            const speed = positions[positions.length - 1].speed;
            verify(speed > 300 && speed < 3000, "the speed of the last move is that of the drag, not " + speed);
        }

        function test_a_drag_with_the_mouse_moves_in_steps_over_its_duration() {
            compare(run([dragsWithTheMouse]), "passed");
            checkDrag(false);
        }

        function test_a_drag_with_a_finger_moves_in_steps_over_its_duration() {
            compare(run([dragsWithAFinger]), "passed");
            checkDrag(true);
        }

        function test_a_drag_takes_the_pointer_the_runner_names() {
            compare(run([dragsAsTheRunnerSays]), "passed");
            verify(root.positions().every(move => !move.finger), "the mouse by default");
            compare(root.positions().length, 11);
            root.moves = [];
            touchInput = true;
            outputDir = RunProbe.newRunFolder();
            compare(run([dragsAsTheRunnerSays]), "passed");
            verify(root.positions().every(move => move.finger), "a finger where the runner says so");
            compare(root.positions().length, 11);
        }

        function test_a_drag_is_marked_where_it_began_and_where_it_ended() {
            compare(run([dragsWithAFinger]), "passed");
            const picture = outputDir + "/" + stepOf("finger-drag", "drag").screenshot;
            const ratio = RunProbe.imageWidth(picture) / 320;
            // The pad is at (10, 145): the drag went from (30, 170) to
            // (230, 170).
            verify(RunProbe.isMarkRed(picture, 30 * ratio, (170 - 17) * ratio), "upper arm where the drag began");
            verify(RunProbe.isMarkRed(picture, 230 * ratio, (170 - 17) * ratio), "upper arm where the drag ended");
            verify(!RunProbe.isMarkRed(picture, 130 * ratio, (170 - 17) * ratio), "no mark between them");
        }

        // The card starts at 5 and follows the pointer: a way of 60 moves
        // it by 60, whichever pointer drags. Positions counted from the
        // card itself would run away with it.
        function test_an_item_that_follows_the_drag_moves_by_the_drags_way_data() {
            return [
                {
                    tag: "mouse",
                    finger: false
                },
                {
                    tag: "finger",
                    finger: true
                }
            ];
        }

        function test_an_item_that_follows_the_drag_moves_by_the_drags_way(data) {
            dragsWhatFollows.finger = data.finger;
            compare(run([dragsWhatFollows]), "passed");
            compare(root.trail, [65]);
        }

        function test_a_tap_is_one_finger_down_and_up() {
            compare(run([taps]), "passed");
            compare(root.moves.length, 3);
            compare(root.moves[0], "down");
            compare(root.moves[2], "up");
            // The pad is 300 x 50.
            compare(root.moves[1].x, 150);
            compare(root.moves[1].y, 25);
            verify(root.moves[1].finger, "a finger tapped");
        }

        function test_a_tap_on_a_hidden_item_fails_the_step() {
            compare(run([tapsWhatIsHidden]), "failed");
            compare(stepOf("taps-hidden", "tap").note, "TapFailed: hidden is not visible");
        }

        function test_text_and_keys_reach_the_focused_field() {
            compare(run([types]), "passed");
            compare(outline(), ["start/launch ok", "types/type ok"]);
        }

        function test_a_run_folder_that_holds_a_run_is_refused() {
            compare(run([first]), "passed");
            root.trail = [];
            compare(run([first]), "failed");
            compare(resultMessage, "The run folder holds a run already: pass a new one.");
            compare(root.trail, []);
            // The first run's files stay as they were.
            compare(summary().result, "passed");
        }

        // A page anchored to its parent fills the window, also where the
        // platform sends the window no resize event.
        function test_the_content_item_has_the_windows_size() {
            compare(run([readsContentSize]), "passed");
            compare(root.trail, ["320 x 200"]);
        }

        // A window with a header lays out its content itself, below the
        // header: the content keeps that size.
        function test_the_content_below_a_header_keeps_its_size() {
            startApp = () => headedAppComponent.createObject(root);
            compare(run([readsBottomBar]), "passed");
            compare(root.trail, ["content 160, bar ends at 200"]);
        }

        function test_an_app_that_does_not_start_fails_the_launch() {
            startApp = () => null;
            compare(run([first]), "failed");
            compare(outline(), ["start/launch failed"]);
            compare(stepOf("start", "launch").note, "NoApp: startApp gave no window");
            compare(root.trail, []);
        }
    }
}
