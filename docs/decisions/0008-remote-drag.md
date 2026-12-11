# 0008: The remote control drags with a finger

Status: accepted

## Context

Record 0007 left drag out of the remote control: it "waits for an app that needs it". An
app now needed it. It has a list with scroll physics of its own that listens to touch.
`scroll` cannot drive such a list: it sets a scrolling area's position, and this list has
no position to set from outside; it moves only when a finger moves on it. The same holds
for a page that swipes and for a fling, where what is checked is what the gesture does.

What had to be settled:

- Where the touch events come from. The receiver runs inside the app and has no way to
  touch the glass.
- How the moves are spaced. Record 0006 gives a scenario's drag a number of steps; a list
  that takes a speed from the way and the time between two moves needs moves at the times
  a display would deliver them.
- Whether a fling is a command of its own.
- What happens to a command that arrives while a finger is down.
- What happens to a way that leaves the window.

## Decision

- The remote control has `drag`: a finger down on an item, `dx`, `dy` pixels across the
  window in `duration` ms, and up.
- The touch events are made inside the process, with the same Qt Test touch device as
  `tap`. The finger goes down where a tap on the target would, with the same failures.
- There is one move per frame of the display, and each is placed by the clock: where the
  finger is at that time, not a fixed part of the way. A frame that came late does not
  slow the finger down.
- A fling is a drag without `hold`: the finger lifts in the move. With `hold` it rests at
  the end first, and what it dragged stays where it is.
- There is one finger. While a drag is on its way, a tap or a second drag is refused with
  `Busy`.
- A drag that would end outside the window is refused with `DragFailed` before the finger
  goes down, as a tap outside the window is refused.

## Consequences

- The way from the glass through the system to Qt is not exercised. The events enter where
  Qt takes them from the system: no system gesture, no edge the system keeps for itself,
  nothing of the platform plugin's own handling of a touch. A drag that works here shows
  that the app's items answer to touch, not that a hand on the phone gets through to them.
- A drag takes its time. The answer comes after the finger is up, and a fling still runs
  then; a controller waits for the area to stop moving.
- The number of moves depends on the display and on the load, so a test cannot expect a
  fixed count. Qt Quick hands an item the moves of one frame as one.
- A remote drag is not a scenario's drag: one is spaced by frames and the clock in C++,
  the other by steps in QML under Qt Quick Test (record 0006).
- Gestures of two fingers stay uncovered, and a drag cannot be steered once it has begun.
- What ran on an iPhone and what did not is in
  [docs/remote-control.md](../remote-control.md#what-was-run).
