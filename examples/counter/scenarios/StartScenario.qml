// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QuickUiTest

// The app starts with a count of zero. Required: without the start page the
// other scenarios have nothing to work on.
UiScenario {
    id: scenario

    function showsZero(ctx: ScenarioContext) {
        const label = ctx.waitFound("countLabel") as Text;
        ctx.equal(label.text, "0", "the count");
    }

    name: "start"
    required: true
    run: ctx => {
        ctx.step("count-zero", () => scenario.showsZero(ctx));
    }
}
