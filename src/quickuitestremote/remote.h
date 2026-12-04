// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

// The receiver of a remote controller: a line server inside an app's test
// build, through which a program on the same machine (or, for an iPhone,
// on the Mac at the other end of the cable) reads what the app shows and
// taps, scrolls and waits, command by command.
//
// It is for test builds only. An app links this library only into a build
// made for tests, never into the one it ships: whoever reaches the port
// drives the app.

#pragma once

namespace QuickUiTest::Remote {

// Starts the receiver when the environment asks for it, and returns
// whether it listens. Call it once, after the application object exists.
//
//   QUICKUITEST_REMOTE=1        required; without it nothing is started;
//   QUICKUITEST_REMOTE_PORT     the port on the loopback interface. Without
//                               it, or with 0, the system picks one.
//
// The line "QUICKUITEST_REMOTE_PORT=<port>" goes to stderr once the
// receiver listens. It listens on the loopback interface only, takes one
// controller at a time and keeps the app running when a controller goes.
bool start();

} // namespace QuickUiTest::Remote
