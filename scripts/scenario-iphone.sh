# shellcheck shell=bash
# Copyright (c) 2026 qt-quick-uitest contributors
# SPDX-License-Identifier: BSD-3-Clause
#
# The iPhone parts of a scenario run: waking and finding the cable-connected phone through
# devicectl, checking that the scenario program does not run there already, starting it with
# its environment and copying its run folder out of the app's data container.
#
# Sourced by an app's start script, after scenario-run.sh (whose message functions it
# calls). It runs nothing: it defines functions (all named quickuitest_*) and a few
# variables. The functions run `xcrun devicectl` and python3 (which reads devicectl's JSON)
# and print the script's messages, each prefixed with the script's tag; problems go to
# stderr. Bash 3.2 compatible (the Mac's /bin/bash).
#
# The calling script sets before it calls the functions that read them:
#   QUICKUITEST_EXIT_FAILED    its exit code for a failed run
#   QUICKUITEST_EXIT_NO_CABLE  its exit code for a phone that is locked or not on the cable
#   QUICKUITEST_DEVICE_HINT    optional: how to pick another phone, for the message about a
#                              phone that devicectl does not list
#   QUICKUITEST_APP_RUNNING_HINT  optional: what the app adds to the message about a
#                              scenario program that runs on the phone already (why it must
#                              not be ended by hand, say)
#
# How the phone is connected: devicectl's connectionProperties.transportType is "wired" over
# the cable and "localNetwork" over WiFi. transportType is the last known one and survives a
# pulled cable, so tunnelState ("connected", "disconnected", "unavailable") decides whether
# the phone is reachable now.

: "${QUICKUITEST_TAG:?set QUICKUITEST_TAG and source scenario-run.sh before scenario-iphone.sh}"

# Set by quickuitest_resolve_device.
QUICKUITEST_DEVICE_UDID=""
QUICKUITEST_DEVICE_CTL_ID=""
QUICKUITEST_DEVICE_NAME=""
QUICKUITEST_DEVICE_TRANSPORT=""
QUICKUITEST_DEVICE_TUNNEL=""

# What the device lookup prints when the phone is locked or not wired and connected.
quickuitest_print_cable_instructions() {
  cat >&2 <<EOF

Plug the iPhone into this Mac with the USB cable, unlock it, trust the Mac if it asks, and
keep it plugged in and unlocked for the whole run (the app is installed, started and read
back over the cable). Check with: xcrun devicectl list devices
EOF
}

# quickuitest_device_unlocked <wanted>: asks the phone for its lock state. The question
# also brings up devicectl's connection to an idle phone (a wired, unlocked phone shows
# tunnelState "disconnected" until a command needs it, and the connection stays for some
# seconds after one), which quickuitest_resolve_device right after it then sees as
# connected. Returns 1, after a message and the cable instructions, only when the phone
# answers that it is locked; a phone that does not answer is quickuitest_resolve_device's to
# report.
quickuitest_device_unlocked() {
  local wanted="$1"
  command -v xcrun >/dev/null 2>&1 || return 0
  command -v python3 >/dev/null 2>&1 || return 0
  local json locked
  json="$(mktemp -t "$QUICKUITEST_TAG-lock")"
  xcrun devicectl device info lockState --device "$wanted" \
    --json-output "$json" --timeout 30 >/dev/null 2>&1 || true
  locked="$(python3 -I - "$json" <<'PY' 2>/dev/null || true
import json, sys

with open(sys.argv[1]) as f:
    result = json.load(f).get("result") or {}
print("locked" if result.get("passcodeRequired") is True else "")
PY
)"
  rm -f "$json"
  if [ "$locked" = "locked" ]; then
    echo "$QUICKUITEST_TAG: the iPhone '$wanted' is locked." >&2
    quickuitest_print_cable_instructions
    return 1
  fi
}

# quickuitest_resolve_device <wanted>: asks devicectl for the phone named by <wanted> (its
# udid, its devicectl identifier or its name) and how it is connected, and sets the
# QUICKUITEST_DEVICE_* variables. Returns 1, after a message and the cable instructions,
# unless the phone is wired and connected. Ends the script (QUICKUITEST_EXIT_FAILED) when
# devicectl cannot be asked.
quickuitest_resolve_device() {
  local wanted="$1"
  command -v xcrun >/dev/null 2>&1 ||
    quickuitest_die "$QUICKUITEST_EXIT_FAILED" "xcrun is not on PATH (Xcode missing?)"
  command -v python3 >/dev/null 2>&1 ||
    quickuitest_die "$QUICKUITEST_EXIT_FAILED" "python3 is not on PATH (it reads devicectl's device list)"
  local json
  json="$(mktemp -t "$QUICKUITEST_TAG-devices")"
  if ! xcrun devicectl list devices --json-output "$json" >/dev/null 2>&1; then
    rm -f "$json"
    quickuitest_die "$QUICKUITEST_EXIT_FAILED" "xcrun devicectl list devices failed"
  fi
  local found status=0
  found="$(python3 -I - "$json" "$wanted" <<'PY'
import json, sys

with open(sys.argv[1]) as f:
    devices = json.load(f).get("result", {}).get("devices", [])
wanted = sys.argv[2]
for device in devices:
    hardware = device.get("hardwareProperties") or {}
    props = device.get("deviceProperties") or {}
    connection = device.get("connectionProperties") or {}
    keys = [hardware.get("udid"), device.get("identifier"), props.get("name")]
    if wanted in [key for key in keys if key]:
        fields = [
            hardware.get("udid") or "",
            device.get("identifier") or "",
            props.get("name") or "",
            connection.get("transportType") or "",
            connection.get("tunnelState") or "",
        ]
        print("\x1f".join(field.replace("\x1f", " ") for field in fields))
        break
PY
)" || status=$?
  rm -f "$json"
  if [ "$status" != 0 ]; then
    quickuitest_die "$QUICKUITEST_EXIT_FAILED" "could not read the device list of xcrun devicectl (python3 exited $status)"
  fi
  if [ -z "$found" ]; then
    echo "$QUICKUITEST_TAG: no iPhone '$wanted' among devicectl's devices${QUICKUITEST_DEVICE_HINT:+ ($QUICKUITEST_DEVICE_HINT)}." >&2
    quickuitest_print_cable_instructions
    return 1
  fi
  IFS=$'\x1f' read -r QUICKUITEST_DEVICE_UDID QUICKUITEST_DEVICE_CTL_ID QUICKUITEST_DEVICE_NAME \
    QUICKUITEST_DEVICE_TRANSPORT QUICKUITEST_DEVICE_TUNNEL <<<"$found"
  case "$QUICKUITEST_DEVICE_TRANSPORT/$QUICKUITEST_DEVICE_TUNNEL" in
    wired/connected) return 0 ;;
    localNetwork/connected)
      echo "$QUICKUITEST_TAG: $QUICKUITEST_DEVICE_NAME ($QUICKUITEST_DEVICE_UDID) is connected only over WiFi." >&2
      ;;
    *)
      echo "$QUICKUITEST_TAG: $QUICKUITEST_DEVICE_NAME ($QUICKUITEST_DEVICE_UDID) is not connected (tunnelState: ${QUICKUITEST_DEVICE_TUNNEL:-none})." >&2
      ;;
  esac
  quickuitest_print_cable_instructions
  return 1
}

# The line that names the phone quickuitest_resolve_device found.
quickuitest_say_device() {
  quickuitest_say "device: $QUICKUITEST_DEVICE_NAME, udid $QUICKUITEST_DEVICE_UDID, devicectl $QUICKUITEST_DEVICE_CTL_ID, transport $QUICKUITEST_DEVICE_TRANSPORT, tunnel $QUICKUITEST_DEVICE_TUNNEL"
}

# quickuitest_require_device <wanted>: quickuitest_device_unlocked, then
# quickuitest_resolve_device, or the end of the script with QUICKUITEST_EXIT_NO_CABLE.
quickuitest_require_device() {
  quickuitest_device_unlocked "$1" || exit "$QUICKUITEST_EXIT_NO_CABLE"
  quickuitest_resolve_device "$1" || exit "$QUICKUITEST_EXIT_NO_CABLE"
  quickuitest_say_device
}

# quickuitest_dry_run_device <wanted>: the lookup for a dry run. Without a cable-connected,
# unlocked phone it warns and puts <wanted> into QUICKUITEST_DEVICE_UDID and
# QUICKUITEST_DEVICE_CTL_ID, so the commands can be printed.
quickuitest_dry_run_device() {
  if quickuitest_device_unlocked "$1" && quickuitest_resolve_device "$1"; then
    quickuitest_say_device
  else
    QUICKUITEST_DEVICE_UDID="$1"
    QUICKUITEST_DEVICE_CTL_ID="$QUICKUITEST_DEVICE_UDID"
    quickuitest_warn "no cable-connected, unlocked iPhone now: a real run would exit $QUICKUITEST_EXIT_NO_CABLE"
  fi
}

# quickuitest_check_app_not_running <executable> <when>: ends the script
# (QUICKUITEST_EXIT_FAILED) while a process whose executable path ends in <executable>
# (as "/<name>.app/<name>") runs on the phone quickuitest_resolve_device found: two
# programs on one test profile disturb each other. <when> says when the check runs.
quickuitest_check_app_not_running() {
  local executable="$1" when="$2" json status=0 pid
  json="$(mktemp -t "$QUICKUITEST_TAG-processes")"
  xcrun devicectl device info processes --device "$QUICKUITEST_DEVICE_CTL_ID" \
    --json-output "$json" --timeout 60 >/dev/null 2>&1 || status=$?
  if [ "$status" != 0 ]; then
    rm -f "$json"
    quickuitest_die "$QUICKUITEST_EXIT_FAILED" "$when: could not ask the phone for its running processes (xcrun devicectl device info processes exited $status); is it still connected and unlocked?"
  fi
  status=0
  pid="$(python3 -I - "$json" "$executable" <<'PY'
import json, sys

with open(sys.argv[1]) as f:
    processes = (json.load(f).get("result") or {}).get("runningProcesses") or []
for process in processes:
    if str(process.get("executable") or "").endswith(sys.argv[2]):
        print(process.get("processIdentifier"))
        break
PY
)" || status=$?
  rm -f "$json"
  if [ "$status" != 0 ]; then
    quickuitest_die "$QUICKUITEST_EXIT_FAILED" "$when: could not read the phone's process list (python3 exited $status)"
  fi
  if [ -n "$pid" ]; then
    quickuitest_die "$QUICKUITEST_EXIT_FAILED" "$when: the scenario program already runs on the phone (pid $pid): wait until it has ended by itself, or close it on the phone if it was opened there by hand, then run this again${QUICKUITEST_APP_RUNNING_HINT:+ ($QUICKUITEST_APP_RUNNING_HINT)}"
  fi
}

# quickuitest_environment_json <KEY=value>...: the JSON object devicectl takes as the
# program's environment.
quickuitest_environment_json() {
  python3 -I - "$@" <<'PY'
import json, sys

print(json.dumps(dict(word.split("=", 1) for word in sys.argv[1:])))
PY
}

# quickuitest_launch <command...>: runs the command that starts the program on the phone
# (`xcrun devicectl device process launch --console ...`) and waits until the program has
# ended by itself. Its standard input is empty: nothing typed into the terminal reaches the
# app.
quickuitest_launch() {
  "$@" </dev/null
}

# quickuitest_copy_from_container <bundle id> <runs in container> <run id> <dest>: copies
# the run folder <runs in container>/<run id> out of the data container of the app
# <bundle id> on the phone quickuitest_resolve_device found into the local folder <dest>,
# which exists. devicectl's output goes to <dest>/devicectl.log. devicectl may put the
# folder itself or only its content at the destination, so the step log is searched for.
# Returns 1 when the copy fails or brings neither summary.json nor steps.jsonl.
quickuitest_copy_from_container() {
  local bundle_id="$1" runs="$2" run_id="$3" dest="$4"
  local tmp="$dest/.container"
  rm -rf "$tmp"
  mkdir -p "$tmp"
  if ! xcrun devicectl device copy from --device "$QUICKUITEST_DEVICE_CTL_ID" \
    --domain-type appDataContainer --domain-identifier "$bundle_id" \
    --source "$runs/$run_id" --destination "$tmp" --timeout 120 \
    >>"$dest/devicectl.log" 2>&1; then
    rm -rf "$tmp"
    return 1
  fi
  local found
  found="$(find "$tmp" \( -name summary.json -o -name steps.jsonl \) -print -quit)"
  if [ -z "$found" ]; then
    rm -rf "$tmp"
    return 1
  fi
  cp -R "$(dirname "$found")/." "$dest/"
  rm -rf "$tmp"
}
