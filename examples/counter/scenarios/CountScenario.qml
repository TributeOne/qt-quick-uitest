// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QuickUiTest

// Two clicks on "Add one" count to two. The cleanup sets the count back,
// also after a failed step, so a later scenario starts from zero.
UiScenario {
    id: scenario

    function countOf(ctx: ScenarioContext): string {
        return (ctx.find("countLabel") as Text).text;
    }

    function addOne(ctx: ScenarioContext, expected: string) {
        ctx.click("incrementButton");
        ctx.waitUntil(() => scenario.countOf(ctx) === expected, "the count at " + expected);
    }

    function reset(ctx: ScenarioContext) {
        ctx.click("resetButton");
        ctx.waitUntil(() => scenario.countOf(ctx) === "0", "the count at 0");
    }

    name: "count"
    run: ctx => {
        ctx.step("add-one", () => scenario.addOne(ctx, "1"));
        ctx.step("add-another", () => scenario.addOne(ctx, "2"));
    }
    cleanup: ctx => scenario.reset(ctx)
}
