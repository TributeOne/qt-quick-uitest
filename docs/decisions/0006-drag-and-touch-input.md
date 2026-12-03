# 0006: A scenario drags and taps, with the mouse or with a finger

Status: accepted

## Context

A scenario could click, type and press keys. A second app, a gallery of native-feeling
components, has pages that only answer to a pointer that moves while it is down: a list
with its own scroll physics, and a page that swipes back from the left edge. Its
components listen to touch events first, since nothing else arrives on a phone; beside
that they hear the mouse, which ends in the same code.

Three things had to be settled.

- Whether a drag is one jump or a way. Such components take a speed from the way and the
  time between two moves, so a jump in one event is no swipe.
- Where the time of a move comes from. Qt Quick Test gives a touch event the real time,
  but counts the time of a mouse event itself, from the delay each event is given.
- Whether the mouse or a finger drags. Driving with the mouse on a desktop tests the mouse's
  way through a component, not the one a finger takes.

## Decision

- `ScenarioContext` has `drag(target, fromX, fromY, toX, toY, options)`: press, a number of
  moves spread over a duration, release. `steps` (10) and `duration` (300 ms) are options.
- A drag with a finger waits between two moves; a drag with the mouse passes the pause to
  Qt Test as each move's delay. Both give every move a time of its own.
- `ScenarioContext` has `tap(target, x, y)`: `click()` with a finger, one touch point.
- The runner's `touchInput` says whether a drag is a finger's or the mouse's; it is true on
  an iPhone and false elsewhere. An app sets it for a run, and one call overrides it with
  the option `touch`.
- `click()` stays a mouse click on every platform, as scenarios written so far expect.
- A drag is marked on the next picture where it began and where it ended, a tap like a
  click.

## Consequences

- One scenario runs on the Mac and on an iPhone; an app that wants a finger on the Mac too
  sets `touchInput`.
- A scenario shows that a page reacts to a drag (the list moved, the page is back). The
  numbers of a component's physics stay with that component's own tests.
- The harness's tests cover both pointers on macOS. On an iPhone `drag()` and `tap()` ran
  with a finger in an app that uses the harness; the harness's own example has neither.
- There is one touch point. Gestures of two fingers are not covered.
