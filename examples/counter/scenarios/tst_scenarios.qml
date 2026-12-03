// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QuickUiTest
import Counter
import CounterScenarios

// The one entry of a scenario run: creates the app's window (Main) once and
// runs the scenarios below in order, in one test function. A new scenario is
// a file of its own, added to `scenarios` at its place in the run order.
Item {
    id: root

    // On an iPhone the system gives the app's window the whole screen: the
    // run fixes no size there.
    readonly property bool fullScreen: Qt.platform.os === "ios"

    // Qt Quick Test's own window, which the harness hides while the app's
    // window is up.
    width: 200
    height: 100

    Component {
        id: appComponent

        Main {}
    }

    UiTestCase {
        name: "Scenarios"
        when: windowShown

        runId: ScenarioRun.runId
        target: "local"
        outputDir: ScenarioRun.outputDir
        scenarioNames: ScenarioRun.scenarios
        scenarioNamesSource: ScenarioRun.scenariosVariable
        outputMarker: ScenarioRun.outputMarker
        resultMarker: ScenarioRun.resultMarker

        // A fixed size, so pictures have the same size on every run.
        windowWidth: root.fullScreen ? 0 : 360
        windowHeight: root.fullScreen ? 0 : 480

        // Without a parent item: under one, a plain Window keeps a content
        // item without a size on the offscreen platform, and the pictures
        // show the page in the window's corner.
        startApp: () => appComponent.createObject(null)

        scenarios: [
            StartScenario {},
            CountScenario {}
        ]
    }
}
