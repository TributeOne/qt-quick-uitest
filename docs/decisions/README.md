# Decisions

This directory records the decisions that shape the project and the reasons behind them
(architecture decision records). Read it to understand why something is the way it is
before changing it.

| No. | Decision |
|---|---|
| [0001](0001-own-repo-fetched-by-apps.md) | A repo of its own, fetched by the apps that use it |
| [0002](0002-names.md) | Names: `QuickUiTest`, scenarios, and no app's words |
| [0003](0003-scenario-program-by-cmake-function.md) | An app declares its scenario program with one CMake function |
| [0004](0004-start-scripts-as-sourced-libraries.md) | Start scripts: libraries an app's script sources, with the app's names passed in |
| [0005](0005-run-defaults-in-the-harness.md) | The defaults of a run live in the harness, chosen per platform in CMake |
| [0006](0006-drag-and-touch-input.md) | A scenario drags and taps, with the mouse or with a finger |
| [0007](0007-remote-control.md) | An app's test build can be driven command by command |
| [0008](0008-remote-drag.md) | The remote control drags with a finger |

## Adding a record

- One decision per file, named `NNNN-short-title.md` with the next free number.
- Sections: Context (the situation and the options), Decision, Consequences.
- A record is not rewritten when a decision changes. Add a new record and set the old
  one's status to `superseded by NNNN`.
