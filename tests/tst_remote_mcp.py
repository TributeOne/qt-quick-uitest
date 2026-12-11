#!/usr/bin/env python3
# Copyright (c) 2026 qt-quick-uitest contributors
# SPDX-License-Identifier: BSD-3-Clause
"""The MCP server (scripts/remote-mcp.py) with the example's test build on the Mac.

    tst_remote_mcp.py <remote-mcp.py> <counter_remote>

Starts the server on a config of its own, lists its tools and drives the
app through them, offscreen. Prints what failed and exits with 1, else 0.
"""

import json
import os
import subprocess
import sys
import tempfile


def main():
    server_path, program = sys.argv[1], os.path.abspath(sys.argv[2])
    folder = os.path.realpath(tempfile.mkdtemp(prefix="tst_remote_mcp-"))
    config = os.path.join(folder, "remote.json")
    with open(config, "w") as file:
        json.dump(
            {
                "mac": {
                    "program": "${TST_REMOTE_PROGRAM}",
                    "environment": {"QT_QPA_PLATFORM": "offscreen"},
                },
                "screenshots": "shots",
            },
            file,
        )
    environment = dict(os.environ, TST_REMOTE_PROGRAM=program)
    server = subprocess.Popen(
        [sys.executable, server_path, "--config", config],
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
        text=True,
        env=environment,
    )
    failures = []
    ids = iter(range(1, 1000))

    def request(method, params=None):
        message = {"jsonrpc": "2.0", "id": next(ids), "method": method, "params": params or {}}
        server.stdin.write(json.dumps(message) + "\n")
        server.stdin.flush()
        reply = json.loads(server.stdout.readline())
        assert reply["id"] == message["id"], reply
        return reply

    def call(tool, **arguments):
        result = request("tools/call", {"name": tool, "arguments": arguments})["result"]
        text = result["content"][0]["text"]
        return result.get("isError", False), text, result["content"]

    def check(what, condition, seen=None):
        if not condition:
            failures.append(f"{what}: {seen!r}")

    def value(text, *keys):
        """What a tool's JSON answer holds under keys; None for an error text."""
        try:
            found = json.loads(text)
            for key in keys:
                found = found[key]
            return found
        except (ValueError, KeyError, IndexError, TypeError):
            return None

    try:
        reply = request("initialize", {"protocolVersion": "2024-11-05", "capabilities": {}})
        name = reply["result"]["serverInfo"]["name"]
        check("initialize names the server", name == "quickuitest-remote", reply)
        server.stdin.write('{"jsonrpc":"2.0","method":"notifications/initialized"}\n')
        names = [tool["name"] for tool in request("tools/list")["result"]["tools"]]
        expected = ["targets", "start", "stop", "tree", "tap", "click", "drag", "get",
                    "wait", "scroll", "screenshot", "warnings"]
        check("the tools", names == expected, names)
        check("an unknown method is an error", "error" in request("no/such"))

        failed, text, _ = call("tap", target="incrementButton")
        check("a tool before start says so", failed and "call start first" in text, text)

        failed, text, _ = call("targets")
        check("targets names the built program", value(text, "mac", "built") is True, text)

        failed, text, _ = call("start", target="mac")
        check("start starts the app", value(text, "started") is True, text)
        check("start names the platform", value(text, "platform") == "offscreen", text)

        failed, text, _ = call("tree", name="countLabel")
        check("tree lists the label", value(text, "items", 0, "text") == "0", text)

        failed, text, _ = call("tap", target="incrementButton")
        check("tap", not failed, text)
        failed, text, _ = call("wait", target="countLabel", property="text", value="1")
        check("wait sees the count", not failed, text)

        failed, text, _ = call("tap", target={"text": "Reset"})
        check("tap by text", not failed, text)
        failed, text, _ = call("get", target="countLabel", property="text")
        check("get reads the count", value(text, "value") == "0", text)

        failed, text, _ = call("drag", target="incrementButton", dy=30, duration=100, hold=50)
        check("drag", not failed and (value(text, "moves") or 0) >= 1, text)
        failed, text, _ = call("drag", target="incrementButton")
        check("a drag without a way is refused", failed and text.startswith("BadRequest"), text)

        failed, text, _ = call("tap", target="nobody")
        check("a failure is the tool's error", failed, text)
        check("a failure names its type", text == "NotFound: No item named nobody", text)

        failed, text, content = call("screenshot", inline=True)
        path = value(text, "path") or ""
        check("screenshot saves a file", os.path.isfile(path), text)
        check("screenshot is in the config's folder",
              os.path.dirname(path) == os.path.join(folder, "shots"), text)
        check("screenshot inline", [part["type"] for part in content] == ["text", "image"])

        failed, text, _ = call("warnings")
        check("warnings", value(text, "warnings") == [], text)

        # The connection goes, the app stays, and the next start finds it.
        failed, text, _ = call("stop", keepRunning=True)
        check("stop keeps the app", value(text, "stopped") is False, text)
        failed, text, _ = call("start", target="mac")
        check("start finds the running app", value(text, "started") is False, text)

        failed, text, _ = call("stop")
        check("stop ends the app", value(text, "stopped") is True, text)
        failed, text, _ = call("start", target="mac")
        check("start after stop starts anew", value(text, "started") is True, text)
        call("stop")
    finally:
        server.stdin.close()
        server.wait(timeout=20)
    for failure in failures:
        print("FAIL:", failure)
    print("passed" if not failures else f"{len(failures)} failed")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
