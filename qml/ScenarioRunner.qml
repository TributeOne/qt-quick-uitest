// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound
import QtQuick
import QtTest

// Runs scenarios through one app window and records them: the step log, a
// picture per step, the summary and the marker lines (RunRecorder).
//
// A TestCase without a test function of its own: runScenarios() does one whole
// run. UiTestCase adds the one test function a scenario program needs.
TestCase {
    id: runner

    // --- What the embedding program says about the run -------------------

    // The run's name in summary.json.
    property string runId
    // The word of what the app runs against, for summary.json and notes.
    property string target
    // False on a read-only target: mutating scenarios are recorded as
    // skipped.
    property bool mutationsAllowed: true
    // The run folder: steps.jsonl, summary.json and the pictures. Created
    // when missing; it must not hold a run already.
    property string outputDir
    // The scenarios to run as a comma list of names; empty: every scenario but the
    // onlyWhenNamed ones. An unknown name fails the run.
    property string scenarioNames
    // Where scenarioNames came from, for the message about an unknown name.
    property string scenarioNamesSource: "The scenario list"
    // The names of the stdout marker lines "<name>=<run folder>" and
    // "<name>=<result>", printed at the end; empty: no line.
    property string outputMarker
    property string resultMarker
    // The scenarios, in run order.
    property list<UiScenario> scenarios

    // --- The app ---------------------------------------------------------

    // function(): creates the app's window and returns it. Called once, in
    // the step start/launch.
    property var startApp: null
    // function(window), optional: what the app needs before its window is
    // destroyed at the end of the run.
    property var closeApp: null
    // function(), optional: a short fact when the app is not ready for its
    // scenarios (signed out, say); the run then ends with the result
    // not-ready and no further scenario runs. An empty string when it is
    // ready. Asked once: before the first scenario that needs the app
    // ready, or after the last scenario when none did.
    property var notReadyFact: null
    // function(), optional: whether the app can say if it is ready (it
    // has read its stored state, say). notReadyFact is asked only once
    // this holds; the runner waits for it up to launchTimeout, then records
    // start/settled as failed and ends the run. Without it the app has settled
    // as soon as its window shows.
    property var appSettled: null
    // function(), optional: why a mutating scenario must not run although
    // mutationsAllowed holds (the service it would change is not the
    // throwaway one, say); an empty string when it may. Asked before each
    // such scenario; with a reason the scenario is recorded as failed with it and
    // nothing of it runs, not its cleanup either.
    property var mutationRefusal: null
    // The window's size in device-independent units, so pictures have the
    // same size on every run; 0 leaves the app's own size.
    property int windowWidth: 0
    property int windowHeight: 0
    // Hides Qt Quick Test's own window (the one this TestCase lives in)
    // while the app's window is up.
    property bool hideTestWindow: true

    // Whether ScenarioContext.drag() drags with a finger (touch events)
    // or with the mouse, unless the call says so. A finger where the
    // platform has nothing else.
    property bool touchInput: Qt.platform.os === "ios"

    // --- Waits (milliseconds) --------------------------------------------

    // How long a ScenarioContext wait goes on by default, and how often it
    // checks again.
    property int waitTimeout: 20000
    property int waitInterval: 50
    // How long the app's window may take to show.
    property int launchTimeout: 60000
    // How long the app's window may take to become the active one.
    property int activateTimeout: 5000

    // --- The run's state -------------------------------------------------

    // The app's window while a run has one.
    property Window appWindow: null
    // The last run's result: passed, failed or not-ready.
    property string result: ""
    // What to tell the person who started a run that did not pass.
    property string resultMessage: ""
    readonly property RunRecorder recorder: RunRecorder {}

    // The note of a thrown value: its type and message, shortened and
    // without secrets.
    function noteOfError(error: var): string {
        if (error instanceof Error)
            return recorder.noteOf(error.name, error.message);
        return recorder.noteOf("Error", String(error));
    }

    // Where a thrown error came from, for the log: the first frames of
    // its stack, each file without its folder (a source path can name the
    // user).
    function placeOf(error: var): string {
        if (!(error instanceof Error) || !error.stack)
            return "";
        const frames = error.stack.split("\n").slice(0, 6).map(frame => frame.replace(/@.*\//, "@"));
        return "\n  " + frames.join("\n  ");
    }

    // What the log says about a thrown value: its note (shortened and
    // without secrets, as in the step log) and where it came from.
    function logTextOf(error: var): string {
        return noteOfError(error) + placeOf(error);
    }

    // The note for QML warnings: the first one, and how many more.
    function warningsText(warnings: var): string {
        return warnings.length > 1 ? warnings[0] + " (and " + (warnings.length - 1) + " more)" : warnings[0];
    }

    // Makes window the active one, which key events need: they go to the
    // application's focus window. Fails fast when it stays inactive.
    function activate(window: Window) {
        if (window.active)
            return;
        window.requestActivate();
        const started = Date.now();
        while (!window.active) {
            if (Date.now() - started >= activateTimeout) {
                const error = new Error("The app's window did not become active within " + activateTimeout + " ms: the test window must be in front, with no other app or window over it");
                error.name = "WindowNotActive";
                throw error;
            }
            wait(waitInterval);
        }
    }

    // The first item named objectName in the app's window, or null: for
    // the embedding file's own hooks (closeApp, notReadyFact). Scenarios use
    // their ScenarioContext.
    function findInApp(objectName: string): var {
        return appWindow === null ? null : recorder.find(appWindow, objectName);
    }

    function newContext(scenarioName: string): ScenarioContext {
        return contextComponent.createObject(runner, {
            runner: runner,
            scenario: scenarioName
        }) as ScenarioContext;
    }

    function setTestWindowVisible(shown: bool) {
        const own = runner.Window.window;
        if (hideTestWindow && own !== null && own !== appWindow)
            own.visible = shown;
    }

    // The body of the step start/launch: the app's window is created,
    // sized, shown and active. A function of its own, not written into
    // launch()'s arrow: qmllint 6.11 skips a whole file, without a word,
    // over a block-bodied arrow that declares a constant.
    function openApp(context: ScenarioContext) {
        if (!startApp)
            throw context.failure("NoApp", "The runner has no startApp");
        const window = startApp() as Window;
        if (window === null)
            throw context.failure("NoApp", "startApp gave no window");
        appWindow = window;
        if (windowWidth > 0 && windowHeight > 0) {
            window.width = windowWidth;
            window.height = windowHeight;
            // Nobody resizes a window that is not on a screen, and the
            // offscreen platform warns about size limits.
            if (Qt.platform.pluginName !== "offscreen") {
                // A fixed place on its screen: created under Qt Quick
                // Test's small window, it would be centered on that one
                // and could start off the screen.
                window.x = window.screen.virtualX + 80;
                window.y = window.screen.virtualY + 80;
                window.minimumWidth = windowWidth;
                window.maximumWidth = windowWidth;
                window.minimumHeight = windowHeight;
                window.maximumHeight = windowHeight;
            }
        }
        window.visible = true;
        context.waitUntil(() => window.visible && window.width > 0 && window.height > 0, "the app's window shown", launchTimeout);
        // A window's root item takes its size from the window's resize
        // event, and not every platform sends one to a window created here
        // (the offscreen platform under a parent item, an iPhone): a page
        // anchored to its parent would then lie in the window's corner,
        // without a size. The root item is found from the content item: a
        // window with a header has a content item of its own below the
        // header, which it lays out itself and which keeps its size.
        let rootItem = window.contentItem;
        while (rootItem.parent)
            rootItem = rootItem.parent;
        if (rootItem.width !== window.width || rootItem.height !== window.height) {
            rootItem.width = window.width;
            rootItem.height = window.height;
        }
        // Only once the app's window is up: the application must never be
        // without a visible window.
        setTestWindowVisible(false);
        activate(window);
        context.note(window.width + " x " + window.height + ", pixel ratio " + window.screen.devicePixelRatio + ", " + Qt.platform.pluginName);
    }

    // The step start/launch, without a picture. False when it failed
    // (recorded).
    function launch(): bool {
        const context = newContext("start");
        try {
            context.step("launch", () => openApp(context), {
                screenshot: false
            });
        } catch (error) {
            return false;
        } finally {
            context.destroy();
        }
        return true;
    }

    // Waits until appSettled holds. False when it did not within
    // launchTimeout: start/settled is then recorded as failed with a picture.
    function waitedSettled(): bool {
        if (!appSettled)
            return true;
        const started = Date.now();
        while (!appSettled()) {
            if (Date.now() - started >= launchTimeout) {
                const error = new Error("The app did not settle within " + launchTimeout + " ms");
                error.name = "AppNotSettled";
                console.info("the run failed: " + logTextOf(error));
                recorder.record("start", "settled", "failed", Date.now() - started, noteOfError(error), appWindow);
                return false;
            }
            wait(waitInterval);
        }
        return true;
    }

    // Asks notReadyFact; not ready, records start/not-ready as failed
    // with a picture and answers true.
    function foundNotReady(): bool {
        const fact = notReadyFact ? String(notReadyFact()) : "";
        if (fact.length === 0)
            return false;
        recorder.record("start", "not-ready", "failed", 0, fact, appWindow);
        resultMessage = "The app is not ready (" + fact + ")";
        return true;
    }

    // Runs one scenario; true when it failed.
    function runScenario(scenario: UiScenario): bool {
        const context = newContext(scenario.name);
        const started = Date.now();
        let scenarioFailed = false;
        try {
            if (scenario.run)
                scenario.run(context);
        } catch (error) {
            scenarioFailed = true;
            if (!context.failed) {
                // Thrown outside a step: recorded here, with what the
                // window shows.
                console.info("scenario " + scenario.name + " failed: " + logTextOf(error));
                recorder.record(scenario.name, "scenario", "failed", Date.now() - started, noteOfError(error), appWindow);
            }
        }
        if (scenario.cleanup) {
            try {
                context.step("cleanup", () => scenario.cleanup(context));
            } catch (error) {
                scenarioFailed = true;
            }
        }
        scenarioFailed = scenarioFailed || context.failed;
        context.destroy();
        // A click after the scenario's last step marks no picture of the next.
        recorder.clearClicks();
        return scenarioFailed;
    }

    // Runs the scenarios at the positions selected, in order. True when the
    // app turned out not to be ready. The question waits for appSettled; an
    // app that never settles ends the run there (recorded as failed).
    function runSelected(selected: var): bool {
        let stoppedBy = "";
        let asked = false;
        for (const position of selected) {
            const scenario = scenarios[position];
            if (stoppedBy.length === 0 && scenario.needsReady && !asked) {
                asked = true;
                if (!waitedSettled())
                    return false;
                if (foundNotReady())
                    return true;
            }
            const skipped = recorder.skipNote(infoOf(scenario), stoppedBy, mutationsAllowed);
            if (skipped.length > 0) {
                recorder.record(scenario.name, "scenario", "skipped", 0, skipped, null);
                continue;
            }
            const refusal = scenario.mutating && mutationRefusal ? String(mutationRefusal()) : "";
            if (refusal.length > 0) {
                console.info("scenario " + scenario.name + " not run: " + refusal);
                recorder.record(scenario.name, "scenario", "failed", 0, recorder.noteOf("MutationRefused", refusal), null);
                if (scenario.required)
                    stoppedBy = scenario.name;
                continue;
            }
            if (runScenario(scenario) && scenario.required)
                stoppedBy = scenario.name;
        }
        if (stoppedBy.length > 0 || asked)
            return false;
        return waitedSettled() && foundNotReady();
    }

    function infoOf(scenario: UiScenario): var {
        return {
            name: scenario.name,
            mutating: scenario.mutating,
            required: scenario.required,
            onlyWhenNamed: scenario.onlyWhenNamed
        };
    }

    // Ends the app: Qt Quick Test's own window back first, then closeApp,
    // then the app's window goes. The runner's own window is back also
    // when the app destroyed its window itself, and the app's window goes
    // also when closeApp throws (thrown again at the end). A window nobody
    // created dynamically cannot be destroyed: it is hidden, which is no
    // failure.
    function close() {
        const window = appWindow;
        appWindow = null;
        setTestWindowVisible(true);
        if (window === null)
            return;
        let failure = null;
        try {
            if (closeApp)
                closeApp(window);
        } catch (error) {
            failure = error;
        }
        try {
            window.destroy();
        } catch (error) {
            window.visible = false;
        }
        // The deferred deletion runs, so a warning of the teardown is
        // still heard.
        wait(50);
        if (failure !== null)
            throw failure;
    }

    // One whole run: starts the app, runs the selected scenarios in order,
    // closes the app, writes the summary and prints the markers. A run
    // in which no scenario is selected fails (harness/run), while selected
    // scenarios that are all skipped as mutating still pass. Returns
    // the result (also in result); resultMessage says more when it is not
    // passed. A failed scenario is recorded and the next one runs, except
    // after a failed required scenario: then the rest is recorded as skipped.
    function runScenarios(): string {
        result = "";
        resultMessage = "";
        const problem = recorder.begin({
            outputDir: outputDir,
            runId: runId,
            target: target,
            outputMarker: outputMarker,
            resultMarker: resultMarker
        });
        if (problem.length > 0) {
            result = "failed";
            resultMessage = problem;
            return result;
        }
        const started = Date.now();
        let notReady = false;
        try {
            const infos = [];
            for (let index = 0; index < scenarios.length; ++index)
                infos.push(infoOf(scenarios[index]));
            const plan = recorder.plan(infos, scenarioNames, scenarioNamesSource);
            if (plan.problem.length > 0) {
                const unknown = new Error(plan.problem);
                unknown.name = "UnknownScenarios";
                throw unknown;
            }
            if (plan.selected.length === 0) {
                // No scenario defined, or none a run of all scenarios selects: a
                // run that checked nothing never reads as passed.
                const none = new Error("No scenario ran: none is defined or selected");
                none.name = "NoScenarios";
                throw none;
            }
            if (launch())
                notReady = runSelected(plan.selected);
        } catch (error) {
            // Anything the steps did not record yet, so the log never says
            // passed after an error.
            console.info("the run failed: " + logTextOf(error));
            recorder.record("harness", "run", "failed", Date.now() - started, noteOfError(error), null);
        }
        try {
            close();
        } catch (error) {
            recorder.record("harness", "close", "failed", 0, noteOfError(error), null);
        }
        const stray = recorder.takeStrayWarnings();
        if (stray.length > 0)
            recorder.record("harness", "qml-warning", "failed", 0, recorder.noteOf("QmlWarning", warningsText(stray)), null);
        result = recorder.finish(notReady);
        if (result === "failed")
            resultMessage = recorder.failureText();
        return result;
    }

    Component {
        id: contextComponent

        ScenarioContext {}
    }
}
