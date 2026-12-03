# 0005: The defaults of a run live in the harness, chosen per platform in CMake

Status: accepted

## Context

A scenario program needs two settings before its application object exists. On a desktop
it should run offscreen unless the caller names a platform, so an unattended run shows no
window and takes nobody's focus. On an iPhone Qt Quick must render with the basic render
loop: with the threaded loop and the two windows of a run (Qt Quick Test's own and the
app's) the render thread waits for its next drawable while the main thread waits for it,
and no bounded wait of a scenario ends.

The app the harness came from set both in its `main()`, behind `#ifdef Q_OS_IOS`. Every
further app would have to know about the hang and repeat the lines.

## Decision

- The harness has `QuickUiTest::applyRunDefaults()` (`rundefaults.h`), which an app calls
  first in its `main()`.
- It sets each variable only where the caller's environment holds no value.
- The platform is chosen in CMake, as the conventions ask: `rundefaults_ios.cpp` for an
  iPhone, `rundefaults.cpp` otherwise.

## Consequences

- An app that forgets the call runs with Qt's own defaults: with a window on a desktop,
  and on an iPhone with the hang described above.
- A caller overrides either default through the environment (`QT_QPA_PLATFORM=cocoa` for
  the real rendering on a Mac).
- The desktop default is covered by the harness's tests; the iPhone source is built by the
  iOS build of the example and is otherwise tested by hand on a device.
