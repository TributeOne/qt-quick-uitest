# 0002: Names: `QuickUiTest`, scenarios, and no app's words

Status: accepted

## Context

In the app it came from, the harness spoke of "flows" (`AppFlow`, `FlowContext`,
`FlowRunnerCase`, `FlowTestCase`, `FlowRecorder`) and had words of that app in its
interface: a run could end as "signed-out", and a scenario could be marked as one that
"writes" to the service the app talks to.

"Flow" is not a Qt word and is easily mistaken for other tools of that name. "Signed out"
and "writes" describe one kind of app; another app has other reasons why it is not ready
to be tested, or why a scenario must not run against a given target.

## Decision

- The QML module and the C++ namespace are `QuickUiTest`.
- The unit a test author writes is a scenario:

  | Before | Now |
  |---|---|
  | `AppFlow` | `UiScenario` |
  | `FlowContext` | `ScenarioContext` |
  | `FlowRunnerCase` | `ScenarioRunner` |
  | `FlowTestCase` | `UiTestCase` |
  | `FlowRecorder` | `RunRecorder` |

- A run that stops because the app is not in a state to be tested ends as `not-ready`;
  the hook that says so is `notReadyFact`, and a scenario that depends on that state says
  `needsReady` (before: `needsSignIn`).
- The hook that says whether the app can answer that question yet is `appSettled`
  (before: `appReady`), and its step is `start/settled`. With `notReadyFact` beside it,
  "ready" would otherwise mean two things.
- A scenario that changes data at its target is `mutating`; the runner's switch is
  `mutationsAllowed` and its hook `mutationRefusal`.
- File names follow the types, lowercase without separators: `runrecorder`, `steplog`,
  `runfiles`, `clickmarks`.

## Consequences

- An app that used the old names changes its scenarios and its start scripts when it moves
  to this repo; the result string `signed-out` becomes `not-ready` in `summary.json` and
  on the result marker line.
- The harness says nothing about why an app is not ready or why a mutation is refused. The
  app gives the reason as text, and the harness records it.
