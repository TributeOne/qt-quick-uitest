# Contributing

These conventions keep the repo predictable. They follow Qt's own practice wherever Qt has
one: the [Qt Coding Style](https://wiki.qt.io/Qt_Coding_Style), the
[Qt Coding Conventions](https://wiki.qt.io/Coding_Conventions) and the
[QML Coding Conventions](https://doc.qt.io/qt-6/qml-codingconventions.html). When this file
is silent, do what Qt does.

## Language

Everything in the repo is English: code, identifiers, comments, documentation, commit
messages, issues and pull requests.

## Scope

- The harness drives a real Qt Quick app through Qt Quick Test, in ordered scenarios, and
  records a step log, a picture per step and a summary.
- It knows no app. The embedding app passes in its window, its scenarios, the names of its
  marker lines and whatever else is its own.
- A feature is added only when a real app needs it. No features in advance.
- Supported means run: macOS, and an iPhone on a cable. Other platforms are not claimed
  until the harness was run there.
- Views that are not Qt Quick items (native bars over the Qt content, system dialogs) are
  out of reach of Qt Quick Test and do not appear in the pictures.

## Repository layout

```
src/quickuitest/         C++ sources of the QML module
src/quickuitestremote/   C++ sources of the receiver of a remote controller
qml/                     QML types of the module
cmake/                   the CMake functions an app calls
scripts/                 start scripts (run, result, iPhone over devicectl), the MCP server
tests/                   the harness's own tests
examples/                a small app with scenarios, as the README shows it
docs/                    documentation
docs/decisions/          decision records: what was decided and why
```

New top-level directories need a reason that none of the above covers.

## Naming

| Thing | Rule | Example |
|---|---|---|
| QML module URI | `QuickUiTest` | `import QuickUiTest` |
| C++ file | lowercase class name, no separators | `runrecorder.h`, `runrecorder.cpp` |
| Private header | suffix `_p.h` | `runrecorder_p.h` |
| Platform source | suffix per platform | `_ios.mm`, `_macos.mm`, `_darwin.mm` |
| QML file | PascalCase | `ScenarioRunner.qml` |
| Test source | prefix `tst_` | `tst_scenariorunner.cpp`, `tst_runner.qml` |
| CMake module | PascalCase | `QuickUiTestScenarios.cmake` |
| CMake function | prefix `quickuitest_` | `quickuitest_add_scenarios` |
| CMake option and variable | prefix `QUICKUITEST_` | `QUICKUITEST_BUILD_TESTS` |
| Shell script | lowercase with hyphens | `run-scenarios.sh` |
| Documentation | lowercase with hyphens | `writing-scenarios.md` |

- C++ code lives in the namespace `QuickUiTest`. The prefix `Q` is reserved for Qt and is
  not used.
- Type names describe what the type does. Names of apps, services and products do not
  appear in type names.
- Classes and QML types are `PascalCase`, functions, properties and variables `camelCase`,
  members `m_camelCase`, enumerators `PascalCase` in scoped enums.
- Property change signals are named `<property>Changed`. Other signals describe what
  happened or what is asked for.

## C++

- Qt Coding Style: 4 spaces, no tabs, at most 100 columns, `Type *name`, braces on their
  own line for functions and classes and attached for control statements.
- `.clang-format` in the repo root is the reference. Format the lines you touch; do not
  reformat a whole file in a change that does something else.
- `#pragma once` in headers. Include order: own header, this repo, Qt, standard library.
- Qt types and containers in interfaces. No exceptions and no RTTI.
- Types exposed to QML use `QML_ELEMENT` (or `QML_SINGLETON`) and are declared in the
  module's `qt_add_qml_module`. Properties that are not meant to be overridden are `FINAL`.
- Comments say why, not what. They state the constraint the code works around.

## QML

- QML Coding Conventions, including the order inside an object: `id`, property
  declarations, signals, functions, property bindings, child objects, states, transitions.
- New QML passes `qmllint` without warnings. Use `required property` and typed properties
  instead of untyped lookups.

## CMake

- Platform sources are selected in CMake (`if(IOS)`), not with `#ifdef` in shared code.
- Functions are prefixed `quickuitest_`, options and variables `QUICKUITEST_`.
- The repo builds on its own and as a subproject fetched with `FetchContent`. It does not
  change global settings of the project that fetches it.

## Shell scripts

- Bash, with `set -euo pipefail`. A script says in its header what it runs and what it
  prints.
- Values of one machine or one account (the signing team ID, a device ID) come from the
  environment or from a local settings file that git ignores, never from the script.

## Python

- Only the standard library: a script runs with the `python3` that is there, and nothing
  is installed for it.
- A program says in its docstring what it runs and what it prints. Names follow PEP 8;
  lines are at most 100 columns. The file is named like a shell script: `remote-mcp.py`.

## Source files

Every source file starts with:

```
// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause
```

with the comment sign of its language.

## Code derived from other projects

- A file ported from another project keeps a header naming the project, the version it
  was ported from, the original copyright line and its license.
- The project is listed in `THIRD_PARTY_NOTICES.md` with its full license text.

## Tests

- The harness has its own tests: the plain C++ parts and the receiver under Qt Test, the
  runner under Qt Quick Test on a small window of the test's own, the MCP server with the
  example. They run offscreen.
- Test code is not part of the library an app links.
- A change is done when the tests pass on macOS and the iOS build of the example links.
  Changes that touch the run on a device are also tested by hand on a device before a
  release.

## Decisions

A decision that shapes the project (an interface pattern, a license or naming question)
gets a record in `docs/decisions/`; see its README for the format.

## Commits

- One topic per commit. The summary line is imperative, capitalized, at most 70
  characters, without a period: `Add the CMake function for scenario programs`.
- The body says why the change is needed, wrapped at 72 columns.
- No personal data in the repo: no names, email addresses, team IDs, bundle IDs of real
  accounts or absolute home paths. Use `com.example.*` placeholders.

## License

Contributions are licensed under the BSD 3-Clause License (see `LICENSE`).
