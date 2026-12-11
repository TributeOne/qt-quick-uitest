# Driving an app step by step

A scenario is a fixed script. The remote control is for the other case: an agent, or a
person at a terminal, looks at a page of the running app, decides, taps, and looks again.
It has three parts.

- **The receiver** (`src/quickuitestremote`): a library an app links into a test build. It
  listens on a loopback port and takes one command per line.
- **The MCP server** (`scripts/remote-mcp.py`): starts the app on the Mac or on an iPhone
  on a cable, connects to the receiver and offers its commands as tools.
- **The config file**: the project's own, with the program, the bundle id and the phone.

## For test builds only

Whoever reaches the port drives the app: taps, reads every property an item has, takes
pictures. So:

- The receiver is built only where the harness is configured with
  `QUICKUITEST_BUILD_REMOTE=ON`, and it links Qt Test. It belongs in a build made for
  tests, never in the build an app ships: a target of its own, or the app's own target
  behind a build option that is off by default and off in a release.
- Linked in, it still starts only when the environment says `QUICKUITEST_REMOTE=1`.
- It listens on the loopback interface only, on a Mac and on a phone, and takes one
  controller at a time.

## The receiver in an app

```cmake
set(QUICKUITEST_BUILD_REMOTE ON)          # before the harness is fetched
FetchContent_MakeAvailable(quickuitest)

qt_add_executable(my_app_remote remote/main.cpp)
target_link_libraries(my_app_remote PRIVATE my_app_qml Qt::Gui Qt::Qml Qt::Quick)
quickuitest_link_remote(my_app_remote)
```

```cpp
#include "quickuitestremote/remote.h"

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    QQmlApplicationEngine engine;
    engine.loadFromModule("MyApp", "Main");
    QuickUiTest::Remote::start();
    return app.exec();
}
```

`start()` returns false and does nothing without `QUICKUITEST_REMOTE=1`.
`QUICKUITEST_REMOTE_PORT` names the port; without it the system picks one. The line
`QUICKUITEST_REMOTE_PORT=<port>` goes to stderr once the receiver listens. The app's window
is the first Qt Quick window that shows.

`examples/counter/remote/main.cpp` is the example's test build, the target
`counter_remote`.

## The MCP server

```sh
scripts/remote-mcp.py --config remote.json
```

It speaks MCP over stdio and needs only `python3`. For an iPhone it also needs Xcode's
`devicectl` and `iproxy` of libimobiledevice, which forwards a Mac port to the app over the
cable. It checks for `iproxy` and says so when it is missing; it installs nothing.

The config file is JSON. Relative paths count from the file's folder, and `${NAME}` in a
value is taken from the server's environment, so a device or a bundle id of one account
stays out of a file that is committed:

```json
{
  "mac": {
    "program": "build/my_app_remote",
    "arguments": [],
    "environment": {"QT_QPA_PLATFORM": "offscreen"}
  },
  "iphone": {
    "bundleId": "${MY_APP_REMOTE_BUNDLE_ID}",
    "device": "${MY_APP_DEVICE}",
    "port": 47800,
    "app": "build-ios/Release-iphoneos/my_app_remote.app",
    "environment": {}
  },
  "screenshots": "remote-screenshots"
}
```

| Key | Meaning |
|---|---|
| `mac.program` | the test build's program; required for the target `mac` |
| `mac.arguments`, `mac.environment` | what the program is started with |
| `iphone.bundleId` | the test build's bundle id; required for the target `iphone` |
| `iphone.device` | the phone's name, udid or devicectl identifier; default: the one phone on a cable |
| `iphone.port` | the receiver's port on the phone; default 47800 |
| `iphone.app` | the app bundle that `start` installs when asked to |
| `iphone.environment` | what the app is started with |
| `screenshots` | where pictures are saved; default: a folder in the temporary directory |

Building and signing stay with the project. The server starts what was built.

### Tools

| Tool | What it does |
|---|---|
| `targets` | the Mac program and the iPhones `devicectl` sees, and what is connected |
| `start` | starts the app on `mac` or `iphone` and connects; `install`, `restart` |
| `stop` | ends the app as its own quit does; with `keepRunning` only the connection goes |
| `tree` | the visible items, nested: those with a name or a text; `root`, `depth`, `all`; with `name` or `prefix` a flat list by objectName |
| `tap`, `click` | a finger, or the mouse, on an item: in its middle or at `x`, `y`; `force` |
| `drag` | a finger down on an item, `dx`, `dy` pixels across the window in `duration` ms, and up; `hold`, `x`, `y`, `force` |
| `get` | a property of an item, or of the window |
| `wait` | until an item is `visible`, `exists` or is `gone`, or a property has a value; `timeout` |
| `scroll` | an item into view, with a `margin` around it, or a scrolling area `by` an amount |
| `screenshot` | the window as a PNG file; with `inline` also in the answer |
| `warnings` | what the app logged as warning or critical since the last call |

A target is an `objectName`, or `{"text": "..."}` for the one visible item that shows that
text. As in a scenario, of several items of one name the first that shows is meant. More
than one item of a text is an error that lists them.

An item in the tree has `objectName`, `type`, `text`, `enabled`, `x`, `y`, `width`,
`height` (in the window), `onScreen`, and where the item has them `checked`, `value`,
`accessibleName` and `role`. Only visible items are listed; with `root`, what lies in that
item, without the item itself.

`onScreen` is false for an item that is there but outside of what the window shows, below
the fold of a scrolling page for example: `scroll` to it, then `tap`. A tap on such an item
fails instead of landing on whatever lies there.

`covered` is true for an item on screen whose middle lies under another item that would
take a press: a bar over the lower end of a page, a popup. A tap there fails with
`Covered` and names the item on top, unless `force` asks for it anyway. `scroll` says
`covered` in its answer when the item it brought into view still lies under something;
`margin` keeps that many pixels between the item and the scrolling area's edges, the
height of the bar for example. A tap answers with `hit`, the item that took it. An item
that takes no press itself, a label, is never covered: it is tapped for what lies around
it.

`drag` moves what listens to touch the way a finger does: a scrolling area scrolls, a page
swipes, an item with touch handling of its own hears a press, the moves and a release.
`scroll` sets a scrolling area's position and is the quick way to an item; `drag` is for
what the gesture itself does. The finger goes down where a tap on the target would (the
same `x`, `y`, the same failures, `Covered` and `force`), travels `dx`, `dy` pixels in the
window at an even speed, at least one of the two not 0, and lifts at the end. A way that
ends outside of the window is refused with `DragFailed` before the finger goes down: the
finger would leave the window, and no touch is sent. A finger that goes up, `dy` negative,
takes a page's content up with it and shows what lies further down. `duration` is the time
on the way (300 ms; 1 to 10000). Lifted in the move, the finger flings a scrolling area: a
short way in a short time is a fling. With `hold` (0; up to 10000 ms) it rests that long at
the end first, and what it dragged stays where it is; the tests hold for 300 ms. The answer
comes after the finger is up, with `fromX`, `fromY`, `toX`, `toY`, `hit` as for a tap, and
`moves`, the touch moves that were sent: about one a frame of the display, each where the
finger is by the clock. Qt Quick hands an item the moves of one frame as one, so an item
may count fewer. A fling still runs when the answer comes: `wait` for the area's `moving`
to be false. While a drag is on its way the receiver runs no second one and no tap; a
controller on the line never sees that, since a command waits for the answer of the one
before it.

The app outlives its controller. When the server ends or the connection drops, the app
keeps running, and the next `start` finds it and takes it as it is.

## The protocol

The MCP server is one client of the receiver; anything that can open a socket is another.
A command is one JSON object on a line, with `cmd` and the arguments of the table above;
an `id` comes back in the answer. The answer is one line: `{"ok": true, ...}` or
`{"ok": false, "error": {"type": "...", "message": "..."}}`. Commands are answered in
the order they came. Beside the tools' commands there are `hello` (the protocol's version,
the app, the platform, the window) and `quit`.

```sh
QUICKUITEST_REMOTE=1 QUICKUITEST_REMOTE_PORT=47800 build/my_app_remote &
printf '%s\n' '{"cmd":"tap","target":"saveButton"}' | nc 127.0.0.1 47800
```

## Limits

- The receiver sees its own app's Qt Quick items and nothing else: no lock screen, no
  system dialog, no Control Center, no hardware button, no other app, no native view over
  the Qt content. It hears no sound.
- One finger. No text entry or long press yet; they come when an app needs them.
- The touch events of `tap` and `drag` are made inside the app's process, through Qt Test,
  and enter where Qt takes events from the system. The way before that, from the glass
  through the system to Qt, is not exercised: no system gesture, no edge the system keeps
  for itself, and nothing of the platform plugin's own handling of a touch.
- `scroll` to an item needs the item to exist. A row a list has not created yet is reached
  with `scroll` `by` an amount first.
- A picture is what Qt Quick rendered, without the system's bars.
- On an iPhone the app must be in the foreground to render and to answer in time.

## What was run

- macOS: the receiver's tests and the MCP server's test with the example, offscreen.
- iPhone: the example's test build on a phone on a cable, installed and started by the MCP
  server, with `tree`, `tap`, `wait`, `get`, `screenshot`, `warnings`, a dropped and
  retaken connection, and `stop`. A command took about a millisecond over `iproxy`, a
  picture of the whole screen under a tenth of a second. `scroll`, `covered` and `force`
  ran in the receiver's tests on macOS only: the example has no scrolling page and no bar.
  `drag` ran in the receiver's tests on macOS, offscreen, on a Flickable and on an item
  that takes touch itself, and through the MCP server on the example's button. On an
  iPhone it ran in an app that uses the harness, through the MCP server over the cable:
  flings and slow drags over a list that listens to touch itself and over a plain
  Flickable list. The refusal of a drag that would end outside of the window was added
  after that and did not run on an iPhone yet.
