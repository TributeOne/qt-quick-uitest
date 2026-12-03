// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

import QtQuick

// The one test function of a scenario program: a whole run of the scenarios, which
// fails the test unless the run passed.
//
//     UiTestCase {
//         name: "Scenarios"
//         when: windowShown
//         outputDir: ...
//         startApp: () => shell.createObject(root)
//         scenarios: [
//             UiScenario { name: "app-start"; run: ctx => { ... } }
//         ]
//     }
ScenarioRunner {
    function test_scenarios() {
        if (runScenarios() !== "passed")
            fail(resultMessage);
    }
}
