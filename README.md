# qt-quick-uitest

A test harness for Qt Quick apps. Qt Quick Test drives the real app through ordered
scenarios, and the harness records every step: a step log, a picture per step with a mark at
every click, and a summary with the result of the run.

- A scenario is a QML file: named steps that find items by `objectName`, click, tap, drag,
  type and wait with a time limit.
- A run leaves a folder with `steps.jsonl`, `summary.json` and `NN-<scenario>-<step>.png`.
- The harness knows no app. The app passes in its window, its scenarios and the names that
  are its own.

Beside scenarios, an app's test build can be driven step by step: a receiver in the app
takes commands, and an MCP server offers them to an agent as tools (see
[Driving an app step by step](#driving-an-app-step-by-step)).

Supported is what was run: macOS, and an iPhone on a cable (see [Status](#status)). Views
that are not Qt Quick items, such as native bars over the Qt content and system dialogs, are
out of reach of Qt Quick Test and do not appear in the pictures.

## Requirements

- Qt 6.8 or newer with Qt Quick and Qt Quick Test, CMake 3.24 or newer.
- For an iPhone: Xcode with `devicectl`, the iOS Qt and the host Qt of the same version, and
  `python3` for the start scripts.

## Adding it to an app

The app fetches the harness at a pinned commit and keeps no copy:

```cmake
include(FetchContent)
FetchContent_Declare(quickuitest
    GIT_REPOSITORY <URL of this repository>
    GIT_TAG <commit>)
FetchContent_MakeAvailable(quickuitest)
```

It then declares its scenario program, the executable in which Qt Quick Test runs the
scenarios against the app's QML:

```cmake
quickuitest_add_scenarios(my_scenarios
    SOURCES scenarios/tst_scenarios.cpp           # the program's main()
    SCENARIO_DIR scenarios                        # tst_*.qml and the scenario files
    QML_IMPORT_ROOTS ${CMAKE_CURRENT_SOURCE_DIR}/qml   # the app's own QML
    BUNDLE_ID com.example.myapp.scenarios)        # on an iPhone
target_link_libraries(my_scenarios PRIVATE my_app_qmlplugin)
```

| Argument | Meaning |
|---|---|
| `SOURCES` | The program's C++ sources. Required. |
| `SCENARIO_DIR` | The folder of `tst_*.qml` and the scenario files. Required. |
| `QML_IMPORT_ROOTS` | The app's QML folders, for the plugins a static Qt links. |
| `BUNDLE_ID` | The program's bundle id on an iPhone. |
| `INFO_PLIST` | An `Info.plist` template of the app's own; without it Qt's is used. |

Two things to keep apart:

- Put the scenarios in a folder that is not below the source folder of another program.
  The import scan of that program would otherwise walk over them.
- A QML module added to the scenario program (for what the scenarios read from the run)
  needs another URI than the target's name, or an `OUTPUT_DIRECTORY` of its own: by default
  the module's folder is created where the executable goes.

On a desktop the scenario files are read from `SCENARIO_DIR` at run time, so a changed
scenario needs no build. On an iPhone they are embedded in the app bundle, so a changed
scenario needs a build.

## The scenario program

The program's `main()` reads the values of the run, hands them to QML and starts Qt Quick
Test:

```cpp
#include "quickuitest/rundefaults.h"

#include <QtQml/QQmlExtensionPlugin>
#include <QtQuickTest>

Q_IMPORT_QML_PLUGIN(QuickUiTestPlugin)   // and the app's own QML plugin

int main(int argc, char **argv)
{
    QuickUiTest::applyRunDefaults();     // first, before the application object
    // ... read and check the run's values (quickuitest/config.h) ...
    QTEST_SET_MAIN_SOURCE_PATH
    return quick_test_main(argc, argv, "my_scenarios", QUICK_TEST_SOURCE_DIR);
}
```

`applyRunDefaults()` makes a desktop run offscreen and an iPhone run use Qt Quick's basic
render loop, each unless the environment says otherwise. Without the basic loop a run on an
iPhone hangs.

The entry file `tst_scenarios.qml` creates the app's window and lists the scenarios in run
order:

```qml
import QtQuick
import QuickUiTest
import MyApp

Item {
    id: root

    width: 200
    height: 100

    Component {
        id: appComponent

        Main {}
    }

    UiTestCase {
        name: "Scenarios"
        when: windowShown
        runId: "..."                 // the run's name in summary.json
        outputDir: "..."             // the run folder
        outputMarker: "MYAPP_TEST_OUTPUT"
        resultMarker: "MYAPP_TEST_RESULT"
        startApp: () => appComponent.createObject(root)
        scenarios: [
            StartScenario {}
        ]
    }
}
```

A scenario is a file of its own:

```qml
import QtQuick
import QuickUiTest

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
```

`qml/ScenarioContext.qml` lists what a step can do (`find`, `waitFound`, `waitGone`,
`waitUntil`, `click`, `tap`, `drag`, `type`, `key`, `check`, `equal`, `note`),
`qml/UiScenario.qml` what a scenario can say about itself (`required`, `mutating`,
`onlyWhenNamed`, `needsReady`, `cleanup`), and `qml/ScenarioRunner.qml` what the app tells
the runner (`notReadyFact`, `appSettled`, `mutationRefusal`, `closeApp`, `touchInput`, the
window's size and the time limits).

`drag()` moves the pointer in steps over a duration, with the mouse or with a finger
(`touchInput`: a finger on an iPhone, the mouse elsewhere); `tap()` is a click with a finger.
Both ran in the harness's tests on macOS and, in an app that uses the harness, with a finger
on an iPhone.

## What a run leaves

```
<run folder>/
    steps.jsonl                 one JSON object per step
    summary.json                runId, target, result, steps, failed, skipped, ms, startedAt
    02-start-count-zero.png     the app's window after the step, with a mark at each click
    ...
```

The result is `passed`, `failed` or `not-ready` (the app said it is not in a state to be
tested, signed out for example). At the end the program prints two marker lines for a start
script, with the names the app chose: `<outputMarker>=<run folder>` and
`<resultMarker>=<result>`.

## Start scripts

`scripts/` holds the general parts of a start script as Bash libraries that an app's script
sources. The app's script passes in what is its own: its exit codes, the name of its result
marker, the keys of its settings file.

| File | What it gives |
|---|---|
| `scenario-run.sh` | messages, a lock for one run at a time, a command run into a log, the marker lines and `summary.json`, the exit code of a run |
| `scenario-iphone.sh` | the phone through `devicectl`: lock state, cable, running processes, the program's environment, the run folder copied out of the app's container |
| `local-settings.sh` | the reader of a local `KEY=value` file for the values of one machine or account |

The two start scripts of the example show a whole script built on them.

A fetching app finds the libraries in `${quickuitest_SOURCE_DIR}/scripts`, which exists only
once its build was configured. A start script that needs them earlier (the settings reader
gives the values the configure step takes) fetches the harness first, in CMake's script
mode, which needs no Qt. The app keeps the pinned commit in one file that both its
`CMakeLists.txt` and this script include. The folder `cmake/` below is an example; the
two files may lie wherever the app keeps such things:

```cmake
# cmake/QuickUiTestPin.cmake
set(QUICKUITEST_REPOSITORY <URL of this repository>)
set(QUICKUITEST_COMMIT <commit>)
```

```cmake
# cmake/fetch-quickuitest.cmake: cmake -DDEST=<folder> -P cmake/fetch-quickuitest.cmake
include(${CMAKE_CURRENT_LIST_DIR}/QuickUiTestPin.cmake)
include(FetchContent)
FetchContent_Populate(quickuitest
    GIT_REPOSITORY ${QUICKUITEST_REPOSITORY}
    GIT_TAG ${QUICKUITEST_COMMIT}
    SOURCE_DIR ${DEST}/src
    BINARY_DIR ${DEST}/build
    SUBBUILD_DIR ${DEST}/subbuild
    QUIET)
```

The start script then sources `<folder>/src/scripts/...` and passes
`-DFETCHCONTENT_SOURCE_DIR_QUICKUITEST=<folder>/src` to the configure step, so the build
uses the same checkout.

Until the harness is fetched the script has none of its functions, `quickuitest_usage_error`
among them. A script that checks its arguments first keeps the problem and reports it once
the libraries are there, or prints it itself: otherwise a mistyped argument on a machine
without a network ends with the error of the fetch, not with the usage error.

On an iPhone the program is started with `devicectl device process launch --console`, which
hands every signal on to the app: Ctrl-C in the terminal ends the app on the phone at once,
and its run is lost. Let a run end by itself.

## Driving an app step by step

A scenario is a fixed script. For a check by hand, where an agent looks at a page, decides,
taps and looks again, an app links the receiver of a remote controller into a test build:

```cmake
set(QUICKUITEST_BUILD_REMOTE ON)          # before the harness is fetched
quickuitest_link_remote(my_app_remote)
```

and calls `QuickUiTest::Remote::start()` in that build's `main()`. `scripts/remote-mcp.py`
is an MCP server that starts the build on the Mac or on an iPhone on a cable and offers
`tree`, `tap`, `click`, `drag`, `get`, `wait`, `scroll`, `screenshot` and `warnings` as
tools.

The receiver is for test builds only: whoever reaches its port drives the app. It is built
only on request, starts only with `QUICKUITEST_REMOTE=1` in the environment and listens on
the loopback interface. [docs/remote-control.md](docs/remote-control.md) has the config
file, the tools, the protocol and the limits.

## The example

`examples/counter` is a small app with two scenarios. On the Mac, from the repository root:

```sh
examples/counter/run-scenarios.sh              # offscreen
examples/counter/run-scenarios.sh --visible    # with the window
```

It builds into `build-example-macos/` and leaves each run in
`build-example-macos/runs/<runId>/`. `QT_CMAKE` names Qt's `qt-cmake` when it is not on
`PATH`.

On an iPhone, connected by cable and unlocked:

```sh
cp examples/counter/scenarios.env.example examples/counter/scenarios.local.env
# fill in the phone, the signing team id, a bundle id and the two Qt paths
examples/counter/run-scenarios-ios.sh --dry-run   # prints the commands, starts nothing
examples/counter/run-scenarios-ios.sh
```

`scenarios.local.env` is ignored by git: the team id and the device id stay on the machine.

With `-DQUICKUITEST_BUILD_REMOTE=ON` the example also builds `counter_remote`, the app with
the receiver of a remote controller.

## Building and testing the harness itself

```sh
qt-cmake -S . -B build -G Ninja -DQUICKUITEST_BUILD_TESTS=ON -DQUICKUITEST_BUILD_EXAMPLES=ON \
    -DQUICKUITEST_BUILD_REMOTE=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

The tests run offscreen. The iOS build of the example must link:

```sh
<iOS Qt>/bin/qt-cmake -S . -B build-ios -G Xcode -DCMAKE_OSX_SYSROOT=iphoneos \
    -DCMAKE_OSX_ARCHITECTURES=arm64 -DQT_HOST_PATH=<macOS Qt> -DQUICKUITEST_BUILD_EXAMPLES=ON
xcodebuild -project build-ios/QuickUiTest.xcodeproj -scheme counter_scenarios \
    -configuration Release -sdk iphoneos -destination generic/platform=iOS \
    CODE_SIGNING_ALLOWED=NO build
```

## Status

- macOS: the harness's tests and the example's scenarios run, with Qt 6.11.
- iPhone: the example's scenarios run on a phone on a cable, started with
  `run-scenarios-ios.sh` (build, install, run, the run folder copied back), with Qt 6.11.
- The remote control: its tests run on macOS; the example's test build was driven through
  the MCP server on a phone on a cable. What ran where is in
  [docs/remote-control.md](docs/remote-control.md#what-was-run).
- No other platform was run, and none is claimed.

## Documentation

- [docs/remote-control.md](docs/remote-control.md): driving an app's test build command by
  command.
- [CONTRIBUTING.md](CONTRIBUTING.md): the conventions of the repo.
- [docs/decisions/](docs/decisions/README.md): what was decided and why.

## License

BSD 3-Clause, see [LICENSE](LICENSE).
