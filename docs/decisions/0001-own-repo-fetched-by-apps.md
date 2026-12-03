# 0001: A repo of its own, fetched by the apps that use it

Status: accepted

## Context

The harness was written inside one app's repo. A second project, a library with a gallery
app, needs the same harness. The options were to copy it, to move it into the library's
repo, or to give it a repo of its own.

A copy drifts. The library's repo is about native components for Qt Quick, and a test
harness is not one of them; an app that wants only the harness would have to fetch the
library. The app's repo is private and its license is undecided, so it cannot be the place
others fetch from.

The harness has a single author and contains no code from other projects.

## Decision

- The harness lives in its own repo, `qt-quick-uitest`, and that repo is the single source.
- Apps fetch it with CMake's `FetchContent` at a pinned commit. They keep no copy.
- The license is BSD 3-Clause.
- The conventions are those of Qt, written down in `CONTRIBUTING.md`.
- The repo is treated as public from the first commit.

## Consequences

- A change to the harness reaches an app only when the app moves its pinned commit.
- The repo must build on its own and as a fetched subproject, and must not change global
  settings of the project that fetches it.
- Nothing of an embedding app may appear in the harness: no app name, no service name, no
  marker names, no exit codes.
- Supported platforms are those the harness was run on: macOS, and an iPhone on a cable.
