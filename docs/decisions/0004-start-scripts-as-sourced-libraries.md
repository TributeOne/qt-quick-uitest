# 0004: Start scripts: libraries an app's script sources, with the app's names passed in

Status: accepted

## Context

A run is started by a script: it builds the scenario program, starts it, reads the result
and ends with an exit code; for an iPhone it also finds the phone, installs the program and
copies the run folder back. In the app the harness came from, these scripts mixed general
steps with that app's own: the service it runs against, its sign-in, the names of its
variables and marker lines, its exit codes.

The harness knows no app, so it cannot ship a finished start script: every app has other
arguments, other variables and other reasons to end a run. The options were one script
driven by a long list of options, or the general steps as functions.

## Decision

- `scripts/` holds libraries that an app's start script sources. They define functions and
  run nothing by themselves:
  - `scenario-run.sh`: messages, a lock for one run at a time, running a command into a
    log, reading the marker lines and `summary.json`, the exit code of a run;
  - `scenario-iphone.sh`: the phone through `devicectl` (lock state, cable, running
    processes, the program's environment, the copy out of the container);
  - `local-settings.sh`: the reader of a local `KEY=value` settings file.
- Functions are named `quickuitest_*`, variables `QUICKUITEST_*`.
- The app's script passes what is its own in variables: its tag, its exit codes, the name of
  its result marker, the keys of its settings file. No marker name, exit code or variable of
  an app is written in `scripts/`.
- Taken over from the first app are only the steps that are general. Its control of a
  service during a run and its hand-over of a sign-in code stay with that app until a
  second app needs them in a general form.
- The example has two start scripts of its own, for the Mac and for the iPhone, which show
  the whole of a script built on the libraries.

## Consequences

- An app writes its own start script; the example's are the template.
- An app reaches the libraries in the fetched source tree
  (`${quickuitest_SOURCE_DIR}/scripts`), so its script configures the build before it
  sources them, or is told the folder.
- The libraries are Bash 3.2 compatible, since the Mac's `/bin/bash` runs them.
- The iPhone library was taken over from scripts that ran on a phone; in this repo it was
  run only up to the lookup of a phone that is not there. A run on a device is a test by
  hand before a release.
