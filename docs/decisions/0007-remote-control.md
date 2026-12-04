# 0007: An app's test build can be driven command by command

Status: accepted

## Context

A scenario is a fixed script inside the scenario program. An app that uses the harness
wanted the other way too: an agent checks a page by hand, step by step, deciding after each
look. On a Mac that can be done by clicking windows. On an iPhone there is no way from the
Mac where the phone's screen is not mirrored, so the app has to be driven from inside, as
the runner does it, but on command.

What had to be settled:

- Where the driving code lives. The runner's actions are QML inside a Qt Quick Test
  `TestCase`, which a real app does not have, and the app wanted the receiver in a build of
  the real application, not only in the scenario program.
- How a command reaches a phone. `devicectl` copies files and starts programs but forwards
  no port. Files through the app's container would cost a `devicectl` call per command.
- How an agent talks to it.
- How the receiver is kept out of what an app ships.

## Decision

- The receiver is a library of its own, `quickuitestremote`, in C++, built only with
  `QUICKUITEST_BUILD_REMOTE=ON`. An app links it with `quickuitest_link_remote()` to a
  target made for tests and calls `QuickUiTest::Remote::start()`, which does nothing unless
  the environment says `QUICKUITEST_REMOTE=1`. It listens on the loopback interface only.
- It sends pointer events with Qt Test's C++ functions and shares with the scenarios what
  is C++: the item search (`itemsearch.h`: of several items of one name, the first that
  shows). The rule that a pointer reaches only what is visible, enabled and has a size is
  written a second time there, in C++.
- The protocol is one JSON object per line over TCP, answered in order.
- On an iPhone the Mac reaches the port through `iproxy` of libimobiledevice, over the
  cable. It is an optional tool: checked for, named when missing, never installed by the
  harness. It was measured before anything was built on it: about 0.7 ms for a command,
  17 ms for 700 kB.
- Agents use an MCP server, `scripts/remote-mcp.py`, in Python with the standard library
  only. Everything of a project comes from that project's config file.
- The first commands are those the first app needed: tree, tap, click, get, wait, scroll
  (into view, or by an amount), screenshot, warnings. Text entry, drag and long press wait
  for an app that needs them.
- The app outlives its controller: a dropped connection changes nothing in the app, and
  `quit` ends it as its own `Qt.quit()` does.

## Consequences

- The harness is no longer only scenarios, a step log and pictures. The remote control is a
  second way to use the same app, and it records nothing.
- A test build with the receiver links Qt Test and Qt Network. A project needs a build
  variant for it; its normal and release builds stay as they are.
- `scripts/` now holds a Python program beside the shell libraries, and the harness's tests
  need `python3` for one of them.
- A scenario and a remote command find the same item, but a remote tap is not a scenario's
  tap line for line: one is C++, the other QML under Qt Quick Test.
- An iPhone needs `iproxy` on the Mac. The way through files stays unbuilt until a phone
  without it has to be driven.
- The receiver cannot see or press anything of the system, and a picture shows only what Qt
  Quick rendered.
