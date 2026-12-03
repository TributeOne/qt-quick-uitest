// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

import QtQml

// One scenario through the app: a named sequence of steps.
//
//     UiScenario {
//         name: "start-page"
//         run: ctx => {
//             ctx.step("form", () => {
//                 ctx.waitFound("titleLabel");
//             });
//         }
//     }
QtObject {
    // The scenario's name in the step log and in the list of names that
    // selects scenarios.
    property string name
    // The scenario changes what the app runs against: it is recorded as
    // skipped where the runner's mutationsAllowed is false.
    property bool mutating: false
    // The later scenarios depend on it: when it fails, the rest of the run is
    // recorded as skipped.
    property bool required: false
    // The scenario runs only when the list of names has it, never in a run of
    // all scenarios.
    property bool onlyWhenNamed: false
    // The scenario needs the app ready (signed in, say). Before the first such
    // scenario the runner asks its notReadyFact; not ready, the run ends there.
    property bool needsReady: true
    // The scenario's body, function(ctx): its steps through ctx.step(), where
    // ctx is the scenario's ScenarioContext.
    property var run: null
    // function(ctx), optional: the body of a last step "cleanup" that runs
    // whenever the scenario ran, also after a failed step.
    property var cleanup: null
}
