#!/usr/bin/env python3
# Copyright (c) 2026 qt-quick-uitest contributors
# SPDX-License-Identifier: BSD-3-Clause
"""An MCP server (stdio) through which an agent drives an app's test build.

The app links the receiver of this repo (src/quickuitestremote) and listens
on a loopback port. This server starts the app on the Mac or on an iPhone on
a cable, connects to the receiver and offers its commands as tools: tree,
tap, click, drag, get, wait, scroll, screenshot, warnings, beside targets,
start and stop.

    remote-mcp.py --config <file>

It knows no app. The config file, JSON, belongs to the project that uses
it; relative paths count from the file's folder, and "${NAME}" in a value is
taken from this server's environment (a device or a bundle id of one
account stays out of the file that way):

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

Each of "mac" and "iphone" is optional, and so is every key but "program"
and "bundleId". "device" is the phone's name, udid or devicectl identifier;
without it the one phone on a cable is taken. "app" is the bundle that
start installs when asked to.

It needs python3 and, for an iPhone, Xcode's devicectl and iproxy (of
libimobiledevice), which forwards a Mac port to the app over the cable.
Nothing is installed by this server. It prints protocol lines on stdout and
its own notes on stderr.
"""

import argparse
import base64
import hashlib
import json
import os
import re
import shutil
import socket
import subprocess
import sys
import tempfile
import time

SERVER_NAME = "quickuitest-remote"
SERVER_VERSION = "0.1"
MCP_VERSION = "2024-11-05"
DEFAULT_DEVICE_PORT = 47800
# How long a started app may take until its receiver answers.
START_TIMEOUT = 30.0
COMMAND_TIMEOUT = 30.0

TARGET = {
    "description": "The item: its objectName (the first one that shows), or "
    '{"text": "..."} for the one visible item that shows this text.',
    "anyOf": [
        {"type": "string"},
        {"type": "object", "properties": {"text": {"type": "string"}}, "required": ["text"]},
    ],
}

TOOLS = [
    {
        "name": "targets",
        "description": "Says where the app can be started: the Mac program of the config "
        "and the iPhones devicectl sees, and what is connected now.",
        "inputSchema": {"type": "object", "properties": {}},
    },
    {
        "name": "start",
        "description": "Starts the app's test build with its receiver on and connects to it. "
        "An app that already runs with a receiver is taken as it is. One app at a time.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "target": {"type": "string", "enum": ["mac", "iphone"]},
                "device": {
                    "type": "string",
                    "description": "iPhone only: name, udid or devicectl identifier; "
                    "default: the config's, else the one phone on a cable.",
                },
                "install": {
                    "type": "boolean",
                    "description": "iPhone only: install the config's app bundle first.",
                },
                "restart": {
                    "type": "boolean",
                    "description": "End an app that already runs and start it anew.",
                },
            },
            "required": ["target"],
        },
    },
    {
        "name": "stop",
        "description": "Ends the app the way its own quit does and closes the connection. "
        "With keepRunning the app stays and only the connection goes.",
        "inputSchema": {
            "type": "object",
            "properties": {"keepRunning": {"type": "boolean"}},
        },
    },
    {
        "name": "tree",
        "description": "Lists the visible items of the app's window: objectName, type, text, "
        "enabled, x/y/width/height in the window, onScreen (false: there, but outside of "
        "what the window shows; scroll to it), covered (true: another item lies over its "
        "middle and would take a press), checked, value, accessibleName and role where "
        "set. Hidden items are not listed. By default the items that have a name or a "
        "text, nested. With name or prefix: a flat list of the items whose objectName "
        "matches.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "root": dict(
                    TARGET,
                    description="List only what lies in this item, without the item itself.",
                ),
                "name": {"type": "string", "description": "Only items of this objectName."},
                "prefix": {
                    "type": "string",
                    "description": "Only items whose objectName starts with this.",
                },
                "depth": {"type": "integer", "description": "Levels below the root; 0: one."},
                "all": {"type": "boolean", "description": "Also items without name and text."},
            },
        },
    },
    {
        "name": "tap",
        "description": "Taps an item with one finger, in its middle or at x/y inside it. "
        "Fails when the item is hidden, disabled or outside of what the window shows, and "
        "with Covered when another item lies over that place and would take the tap "
        "(force: tap anyway). Answers with hit: the item that took the tap.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "target": TARGET,
                "x": {"type": "number"},
                "y": {"type": "number"},
                "force": {"type": "boolean"},
            },
            "required": ["target"],
        },
    },
    {
        "name": "click",
        "description": "As tap, with the left mouse button.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "target": TARGET,
                "x": {"type": "number"},
                "y": {"type": "number"},
                "force": {"type": "boolean"},
            },
            "required": ["target"],
        },
    },
    {
        "name": "drag",
        "description": "Drags one finger: down on an item, in its middle or at x/y inside "
        "it (refused where a tap is: hidden, disabled, outside, Covered unless force), then "
        "dx/dy pixels across the window in duration milliseconds, then up. A way that ends "
        "outside of the window is refused before the finger goes down. What listens to "
        "touch moves with it: a scrolling area scrolls (finger up: dy negative, the content "
        "goes down the page), a page swipes. Lifted in the move the finger flings; with "
        "hold it rests that long at the end first, and what it dragged stays there. Answers "
        "after the finger is up, with fromX/fromY, toX/toY and moves: the touch moves sent. "
        "The touch events are made inside the app, through Qt.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "target": TARGET,
                "x": {"type": "number"},
                "y": {"type": "number"},
                "dx": {"type": "number", "description": "Pixels to the right; left: negative."},
                "dy": {"type": "number", "description": "Pixels down; up: negative."},
                "duration": {
                    "type": "integer",
                    "description": "Milliseconds on the way; default 300, at most 10000.",
                },
                "hold": {
                    "type": "integer",
                    "description": "Milliseconds at the end before the finger lifts; "
                    "default 0, at most 10000.",
                },
                "force": {"type": "boolean"},
            },
            "required": ["target"],
        },
    },
    {
        "name": "get",
        "description": "Reads a property of an item, or of the app's window without a target.",
        "inputSchema": {
            "type": "object",
            "properties": {"target": TARGET, "property": {"type": "string"}},
            "required": ["property"],
        },
    },
    {
        "name": "wait",
        "description": "Waits, without polling from outside, until an item is visible (the "
        "default), exists or is gone, or until a property (of the target, or of the window) "
        "has a value. Fails with Timeout and what was there instead.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "target": TARGET,
                "state": {"type": "string", "enum": ["visible", "exists", "gone"]},
                "property": {"type": "string"},
                "value": {"description": "The value the property is to have."},
                "timeout": {"type": "integer", "description": "Milliseconds; default 5000."},
            },
        },
    },
    {
        "name": "scroll",
        "description": "With a target: moves every scrolling area around the item so that "
        "it shows. With by: moves a scrolling area down by that many pixels (up: negative): "
        "the target when it is one, else the one around the target, else the first that "
        "shows. Answers when the area rests, with covered: true when another item (a bar "
        "over the area's end) still lies over the target: scroll again with a margin, the "
        "room in pixels to keep between the item and the area's edges.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "target": TARGET,
                "by": {"type": "number"},
                "margin": {"type": "number"},
            },
        },
    },
    {
        "name": "screenshot",
        "description": "Takes a picture of the app's window (only the app's own Qt Quick "
        "content) and saves it as a PNG; answers with the file's path. With inline the "
        "picture itself comes back too.",
        "inputSchema": {
            "type": "object",
            "properties": {"inline": {"type": "boolean"}},
        },
    },
    {
        "name": "warnings",
        "description": "The warnings and critical messages the app logged since the last "
        "call (QML's own among them).",
        "inputSchema": {"type": "object", "properties": {}},
    },
]

RECEIVER_COMMANDS = {
    "tree", "tap", "click", "drag", "get", "wait", "scroll", "screenshot", "warnings",
}


class Failure(Exception):
    """What a tool answers instead of a result."""


def note(text):
    print(f"{SERVER_NAME}: {text}", file=sys.stderr, flush=True)


def expand(value, where):
    """Replaces ${NAME} in the strings of a config value by the environment's."""
    if isinstance(value, str):

        def replace(match):
            name = match.group(1)
            if name not in os.environ:
                raise Failure(f"The config's {where} names ${{{name}}}, which is not set.")
            return os.environ[name]

        return re.sub(r"\$\{([A-Za-z_][A-Za-z0-9_]*)\}", replace, value)
    if isinstance(value, list):
        return [expand(entry, where) for entry in value]
    if isinstance(value, dict):
        return {key: expand(entry, where) for key, entry in value.items()}
    return value


class Connection:
    """The line connection to one receiver."""

    def __init__(self, port):
        self.sock = socket.create_connection(("127.0.0.1", port), timeout=5)
        self.sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        self.reader = self.sock.makefile("rb")

    def ask(self, command, timeout=COMMAND_TIMEOUT):
        self.sock.settimeout(timeout)
        self.sock.sendall(json.dumps(command).encode() + b"\n")
        line = self.reader.readline()
        if not line:
            raise ConnectionError("the app closed the connection")
        return json.loads(line)

    def close(self):
        try:
            self.reader.close()
            self.sock.close()
        except OSError:
            pass


def connect(port, wait, alive=lambda: True):
    """A connection whose receiver answered hello, or None after `wait` seconds."""
    end = time.monotonic() + wait
    while True:
        connection = None
        try:
            connection = Connection(port)
            hello = connection.ask({"cmd": "hello"}, timeout=5)
            if hello.get("ok"):
                return connection, hello
        except (OSError, ValueError):
            pass
        if connection:
            connection.close()
        if time.monotonic() >= end or not alive():
            return None, None
        time.sleep(0.2)


def free_port():
    with socket.socket() as probe:
        probe.bind(("127.0.0.1", 0))
        return probe.getsockname()[1]


def tail(path, lines=8):
    try:
        with open(path, errors="replace") as file:
            return "".join(file.readlines()[-lines:]).strip()
    except OSError:
        return ""


def devicectl(arguments, timeout=120):
    """Runs devicectl with a JSON file as its output; (exit code, JSON, log)."""
    if not shutil.which("xcrun"):
        raise Failure("xcrun is not on PATH (Xcode missing?).")
    with tempfile.TemporaryDirectory() as folder:
        path = os.path.join(folder, "out.json")
        done = subprocess.run(
            ["xcrun", "devicectl", *arguments, "--json-output", path],
            stdin=subprocess.DEVNULL,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            timeout=timeout,
            check=False,
        )
        try:
            with open(path) as file:
                result = json.load(file)
        except (OSError, ValueError):
            result = {}
    return done.returncode, result, done.stdout


def phones():
    code, result, log = devicectl(["list", "devices"])
    if code != 0:
        raise Failure("xcrun devicectl list devices failed:\n" + log.strip()[-600:])
    found = []
    for device in result.get("result", {}).get("devices", []):
        hardware = device.get("hardwareProperties") or {}
        if hardware.get("deviceType") not in (None, "iPhone", "iPad"):
            continue
        connection = device.get("connectionProperties") or {}
        found.append(
            {
                "name": (device.get("deviceProperties") or {}).get("name") or "",
                "udid": hardware.get("udid") or "",
                "identifier": device.get("identifier") or "",
                "transport": connection.get("transportType") or "",
            }
        )
    return found


def on_cable(phone):
    # The tunnel's state says nothing here: devicectl opens the tunnel to a
    # phone on a cable when a command needs it.
    return phone["transport"] == "wired"


def require_unlocked(phone):
    code, result, log = devicectl(
        ["device", "info", "lockState", "--device", phone["identifier"], "--timeout", "30"]
    )
    if code != 0:
        raise Failure(
            f"The iPhone {phone['name']} does not answer (unlocked, trusting this Mac, "
            "developer mode on?):\n" + log.strip()[-600:]
        )
    if (result.get("result") or {}).get("passcodeRequired") is True:
        raise Failure(f"The iPhone {phone['name']} is locked: unlock it and call start again.")


class Server:
    def __init__(self, config_path):
        self.config_path = os.path.abspath(config_path)
        self.folder = os.path.dirname(self.config_path)
        with open(self.config_path) as file:
            self.config = json.load(file)
        digest = hashlib.sha1(self.config_path.encode()).hexdigest()[:12]
        # Where a Mac program this server started listens, for a later
        # server of the same config to find it again.
        self.state_path = os.path.join(tempfile.gettempdir(), f"{SERVER_NAME}-{digest}.json")
        self.connection = None
        self.target = None
        self.proxy = None
        self.shots = 0

    # The config

    def section(self, name):
        section = self.config.get(name)
        if not isinstance(section, dict):
            raise Failure(f'The config {self.config_path} has no "{name}".')
        return expand(section, f'"{name}"')

    def path(self, value):
        return os.path.normpath(os.path.join(self.folder, value))

    # The connection

    def drop(self):
        if self.connection:
            self.connection.close()
        self.connection = None
        self.target = None
        if self.proxy:
            self.proxy.terminate()
            try:
                self.proxy.wait(timeout=5)
            except subprocess.TimeoutExpired:
                self.proxy.kill()
            self.proxy = None

    def ask(self, command, timeout=COMMAND_TIMEOUT):
        if not self.connection:
            raise Failure("No app is connected: call start first.")
        try:
            return self.connection.ask(command, timeout)
        except (OSError, ValueError) as error:
            self.drop()
            raise Failure(
                f"The connection to the app was lost ({error}). The app may still run: "
                "call start to connect again."
            ) from error

    # The tools

    def tool_targets(self, _arguments):
        answer = {"connected": self.target}
        if isinstance(self.config.get("mac"), dict):
            program = self.path(self.section("mac").get("program", ""))
            answer["mac"] = {"program": program, "built": os.path.isfile(program)}
        if isinstance(self.config.get("iphone"), dict):
            answer["iphones"] = [
                {"name": phone["name"], "onCable": on_cable(phone)} for phone in phones()
            ]
            answer["iproxy"] = bool(shutil.which("iproxy"))
        return answer

    def tool_start(self, arguments):
        target = arguments.get("target")
        if target not in ("mac", "iphone"):
            raise Failure('start takes the target "mac" or "iphone".')
        self.drop()
        if target == "mac":
            hello, started = self.start_mac(bool(arguments.get("restart")))
        else:
            hello, started = self.start_iphone(arguments)
        self.target = target
        hello.pop("ok", None)
        return {"target": target, "started": started, **hello}

    def start_mac(self, restart):
        section = self.section("mac")
        program = self.path(section.get("program", ""))
        try:
            with open(self.state_path) as file:
                port = json.load(file).get("port")
        except (OSError, ValueError):
            port = None
        if port:
            self.connection, hello = connect(port, 0)
            if self.connection and not restart:
                return hello, False
            if self.connection:
                self.connection.ask({"cmd": "quit"})
                self.connection.close()
                self.connection = None
                time.sleep(0.5)
        if not os.path.isfile(program):
            raise Failure(f"The config's program {program} does not exist; build it first.")
        port = free_port()
        environment = dict(os.environ)
        environment.update(section.get("environment") or {})
        environment.update({"QUICKUITEST_REMOTE": "1", "QUICKUITEST_REMOTE_PORT": str(port)})
        log_path = self.state_path[: -len(".json")] + ".log"
        with open(log_path, "w") as log:
            # A session of its own: the app outlives this server.
            process = subprocess.Popen(
                [program, *(section.get("arguments") or [])],
                stdin=subprocess.DEVNULL,
                stdout=log,
                stderr=subprocess.STDOUT,
                env=environment,
                start_new_session=True,
            )
        self.connection, hello = connect(port, START_TIMEOUT, lambda: process.poll() is None)
        if not self.connection:
            ended = process.poll()
            if ended is None:
                process.terminate()
            raise Failure(
                "The program "
                + (f"ended with {ended}" if ended is not None else "did not answer")
                + " before its receiver did. Does it call QuickUiTest::Remote::start()?"
                + f" Its output ({log_path}):\n{tail(log_path)}"
            )
        with open(self.state_path, "w") as file:
            json.dump({"port": port, "pid": process.pid}, file)
        return hello, True

    def start_iphone(self, arguments):
        section = self.section("iphone")
        bundle_id = section.get("bundleId")
        if not bundle_id:
            raise Failure('The config\'s "iphone" has no "bundleId".')
        if not shutil.which("iproxy"):
            raise Failure(
                "iproxy is not on PATH. It forwards a Mac port to the app over the cable and "
                "comes with libimobiledevice (Homebrew: brew install libimobiledevice). This "
                "server installs nothing."
            )
        phone = self.phone(arguments.get("device") or section.get("device"))
        require_unlocked(phone)
        device_port = int(section.get("port") or DEFAULT_DEVICE_PORT)
        local_port = free_port()
        self.proxy = subprocess.Popen(
            ["iproxy", f"{local_port}:{device_port}", "-u", phone["udid"]],
            stdin=subprocess.DEVNULL,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
        )
        time.sleep(0.5)
        restart = bool(arguments.get("restart"))
        install = bool(arguments.get("install"))
        self.connection, hello = connect(local_port, 0)
        if self.connection and not restart and not install:
            return hello, False
        if self.connection:
            self.connection.ask({"cmd": "quit"})
            self.connection.close()
            self.connection = None
            time.sleep(1.0)
        if install:
            if not section.get("app"):
                raise Failure('The config\'s "iphone" has no "app" to install.')
            bundle = self.path(section["app"])
            if not os.path.isdir(bundle):
                raise Failure(f"The config's app {bundle} does not exist; build it first.")
            code, _result, log = devicectl(
                ["device", "install", "app", "--device", phone["identifier"], bundle], 300
            )
            if code != 0:
                raise Failure("The install failed:\n" + log.strip()[-800:])
        environment = dict(section.get("environment") or {})
        environment.update(
            {"QUICKUITEST_REMOTE": "1", "QUICKUITEST_REMOTE_PORT": str(device_port)}
        )
        launch = ["device", "process", "launch", "--device", phone["identifier"]]
        if restart:
            launch.append("--terminate-existing")
        launch += ["--environment-variables", json.dumps(environment), bundle_id]
        code, _result, log = devicectl(launch)
        if code != 0:
            raise Failure(
                "The app could not be started (is it installed and its developer trusted on "
                "the phone?):\n" + log.strip()[-800:]
            )
        self.connection, hello = connect(local_port, START_TIMEOUT)
        if not self.connection:
            raise Failure(
                "The app was started but its receiver did not answer. It may have been "
                "running already without one (try restart), or it does not call "
                "QuickUiTest::Remote::start()."
            )
        return hello, True

    def phone(self, wanted):
        found = phones()
        if wanted:
            for phone in found:
                if wanted in (phone["name"], phone["udid"], phone["identifier"]):
                    if not on_cable(phone):
                        raise Failure(f"The iPhone {phone['name']} is not connected by cable.")
                    return phone
            raise Failure("devicectl sees no such iPhone.")
        wired = [phone for phone in found if on_cable(phone)]
        if len(wired) == 1:
            return wired[0]
        if not wired:
            raise Failure("No iPhone is connected by cable.")
        raise Failure(
            "More than one iPhone is on a cable; name one: "
            + ", ".join(phone["name"] for phone in wired)
        )

    def tool_stop(self, arguments):
        if not self.connection:
            return {"stopped": False, "note": "No app was connected."}
        keep = bool(arguments.get("keepRunning"))
        if not keep:
            try:
                self.connection.ask({"cmd": "quit"}, timeout=5)
            except (OSError, ValueError):
                pass
            if self.target == "mac":
                try:
                    os.remove(self.state_path)
                except OSError:
                    pass
        self.drop()
        return {"stopped": not keep}

    def tool_screenshot(self, arguments):
        answer = self.ask({"cmd": "screenshot"})
        if not answer.get("ok"):
            return answer
        data = answer.pop("data")
        folder = self.path(self.config["screenshots"]) if self.config.get("screenshots") else (
            os.path.join(tempfile.gettempdir(), f"{SERVER_NAME}-screenshots")
        )
        os.makedirs(folder, exist_ok=True)
        self.shots += 1
        name = time.strftime("%Y%m%d-%H%M%S") + f"-{self.shots:03d}.png"
        answer["path"] = os.path.join(folder, name)
        with open(answer["path"], "wb") as file:
            file.write(base64.b64decode(data))
        if arguments.get("inline"):
            answer["_image"] = data
        return answer

    def call(self, name, arguments):
        if name == "targets":
            return self.tool_targets(arguments)
        if name == "start":
            return self.tool_start(arguments)
        if name == "stop":
            return self.tool_stop(arguments)
        if name == "screenshot":
            return self.tool_screenshot(arguments)
        if name in RECEIVER_COMMANDS:
            timeout = COMMAND_TIMEOUT
            if name == "wait":
                timeout += float(arguments.get("timeout", 5000)) / 1000
            return self.ask({"cmd": name, **arguments}, timeout)
        raise Failure(f"No tool {name}.")

    # The protocol

    def answer_call(self, params):
        try:
            result = self.call(params.get("name"), params.get("arguments") or {})
        except Failure as failure:
            return {"content": [{"type": "text", "text": str(failure)}], "isError": True}
        except subprocess.TimeoutExpired as error:
            return {"content": [{"type": "text", "text": f"Timed out: {error}"}], "isError": True}
        image = result.pop("_image", None)
        failed = result.get("ok") is False
        if failed:
            error = result.get("error") or {}
            text = f"{error.get('type', 'Failed')}: {error.get('message', '')}"
            if error.get("matches"):
                text += "\n" + json.dumps(error["matches"])
        else:
            result.pop("ok", None)
            text = json.dumps(result, ensure_ascii=False)
        content = [{"type": "text", "text": text}]
        if image:
            content.append({"type": "image", "data": image, "mimeType": "image/png"})
        return {"content": content, "isError": failed}

    def handle(self, message):
        method = message.get("method")
        params = message.get("params") or {}
        if method == "initialize":
            return {
                "protocolVersion": params.get("protocolVersion") or MCP_VERSION,
                "capabilities": {"tools": {}},
                "serverInfo": {"name": SERVER_NAME, "version": SERVER_VERSION},
            }
        if method == "ping":
            return {}
        if method == "tools/list":
            return {"tools": TOOLS}
        if method == "tools/call":
            return self.answer_call(params)
        return None

    def serve(self):
        for line in sys.stdin:
            line = line.strip()
            if not line:
                continue
            try:
                message = json.loads(line)
            except ValueError:
                continue
            if not isinstance(message, dict) or "id" not in message:
                # A notification: nothing to answer.
                continue
            result = self.handle(message)
            reply = {"jsonrpc": "2.0", "id": message["id"]}
            if result is None:
                reply["error"] = {"code": -32601, "message": "Method not found"}
            else:
                reply["result"] = result
            sys.stdout.write(json.dumps(reply, ensure_ascii=False) + "\n")
            sys.stdout.flush()
        # The client went: the connection goes, the app stays.
        self.drop()


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--config", required=True, help="the project's config file (JSON)")
    arguments = parser.parse_args()
    try:
        server = Server(arguments.config)
    except (OSError, ValueError) as error:
        note(f"cannot read the config {arguments.config}: {error}")
        return 2
    server.serve()
    return 0


if __name__ == "__main__":
    sys.exit(main())
