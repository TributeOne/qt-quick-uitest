// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

// What a scenario program's environment says when the caller said nothing:
// the platform plugin and the render loop a run needs on the platform it
// was built for.

#pragma once

namespace QuickUiTest {

// Sets the defaults of a run, each only where the caller's environment
// holds no value. Call it first in main(), before the application object
// exists: Qt reads both variables when it starts.
//
// On a desktop QT_QPA_PLATFORM becomes "offscreen": an unattended run shows
// no window and takes nobody's focus. A caller who wants the real rendering
// names the platform.
//
// On an iPhone QSG_RENDER_LOOP becomes "basic", and the platform stays the
// device's own. With the threaded loop and the two windows of a run (Qt
// Quick Test's own and the app's) the render thread waits for its next
// drawable while the main thread waits for it, and no bounded wait of a
// scenario ends.
void applyRunDefaults();

} // namespace QuickUiTest
