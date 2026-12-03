# Decisions

This directory records the decisions that shape the project and the reasons behind them
(architecture decision records). Read it to understand why something is the way it is
before changing it.

| No. | Decision |
|---|---|
| [0001](0001-own-repo-fetched-by-apps.md) | A repo of its own, fetched by the apps that use it |
| [0002](0002-names.md) | Names: `QuickUiTest`, scenarios, and no app's words |

## Adding a record

- One decision per file, named `NNNN-short-title.md` with the next free number.
- Sections: Context (the situation and the options), Decision, Consequences.
- A record is not rewritten when a decision changes. Add a new record and set the old
  one's status to `superseded by NNNN`.
