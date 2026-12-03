# qt-quick-uitest

A test harness for Qt Quick apps: Qt Quick Test drives the real app through ordered
scenarios and writes a step log and a picture per step. BSD-3-Clause.

This repo is public or meant to be published. Treat it as public at all times.

It is the single source of the harness. Apps fetch it with CMake's `FetchContent` at a
pinned commit; they do not keep a copy.

## Rules

- The conventions in @CONTRIBUTING.md are binding: layout, naming, code style, tests,
  commits. When they are silent, do what Qt itself does. Do not invent a new pattern when
  the repo already has one.
- Everything written into the repo is English, including commit messages, even when the
  conversation with the user is in another language.
- Commits only after the user approved them in the current task. Show the diff summary
  and the commit message first. Never push or change anything on GitHub without being
  asked.
- No personal data in any file or commit: no real names, email addresses, Apple team IDs,
  personal bundle IDs or absolute home paths.
- The harness knows no app. No app name, service name, marker name or exit code of an
  embedding app appears in `src/`, `qml/`, `cmake/` or `scripts/`; the embedding app
  passes them in.
- Add nothing in advance. A feature enters the repo when an app needs it.
- Only what was run counts as supported: macOS, and an iPhone on a cable. Do not claim
  another platform before it was run there.
- Before adding a file or directory, check where CONTRIBUTING.md puts it. If no rule
  fits, ask instead of creating a new place.
- When a decision that shapes the project is made with the user, add a record to
  `docs/decisions/` (context, decision, consequences) in the same task.
- If a convention turns out to be wrong or missing, propose a change to CONTRIBUTING.md
  instead of deviating silently.
- Workflow files (`.flow/`, `.claude/`) stay local through `.git/info/exclude` and are
  never committed.

## Verifying a change

- Desktop: build for macOS with the tests on and run `ctest`; the tests run offscreen.
- iOS: the build of the example's scenario bundle must link
  (`xcodebuild ... CODE_SIGNING_ALLOWED=NO build`).
- Report what was run and what was not. Runs on a device are done by the user by hand;
  the signing team ID comes from a local settings file that is never in the repo.
