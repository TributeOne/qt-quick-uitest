# shellcheck shell=bash
# Copyright (c) 2026 qt-quick-uitest contributors
# SPDX-License-Identifier: BSD-3-Clause
#
# The parts of a scenario run that an app's start script needs on every platform: messages,
# the check of a scenario list, a lock for one run at a time, running a command into a log,
# reading the marker lines and summary.json, and the exit code of a run.
#
# Sourced by an app's start script. It runs nothing: it defines functions (all named
# quickuitest_*) and prints nothing until one is called. The functions print the script's
# messages, each prefixed with the script's tag; warnings and errors go to stderr. Bash 3.2
# compatible (the Mac's /bin/bash).
#
# The harness knows no app, so the calling script says what is its own. Before it sources
# this file:
#   QUICKUITEST_TAG             the prefix of every message, e.g. the script's name
# and before it calls the functions that read them:
#   usage                       a function printing the script's usage (quickuitest_usage_error)
#   QUICKUITEST_EXIT_FAILED     the script's exit code for a failed run
#   QUICKUITEST_EXIT_USAGE      its exit code for a usage error
#   QUICKUITEST_EXIT_NOT_READY  its exit code for a run that ended as not-ready
#   QUICKUITEST_PROGRAM         what ran the scenarios, for the result lines
#   QUICKUITEST_RESULT_MARKER   the name of the app's result marker line, for the result lines
#   QUICKUITEST_VERBOSE         1: quickuitest_run_logged also shows the output live
#   QUICKUITEST_NOT_READY_HOOK  optional: a function quickuitest_finish_run calls for a run
#                               that ended as not-ready (it says how to make the app ready)

: "${QUICKUITEST_TAG:?set QUICKUITEST_TAG before sourcing scenario-run.sh}"

# --- messages -------------------------------------------------------------------------------

quickuitest_say() {
  echo "$QUICKUITEST_TAG: $*"
}

quickuitest_warn() {
  echo "$QUICKUITEST_TAG: warning: $*" >&2
}

# quickuitest_die <exit code> <message...>
quickuitest_die() {
  local code="$1"
  shift
  echo "$QUICKUITEST_TAG: $*" >&2
  exit "$code"
}

quickuitest_usage_error() {
  echo "$QUICKUITEST_TAG: $*" >&2
  usage >&2
  exit "$QUICKUITEST_EXIT_USAGE"
}

# One command as a line that can be pasted into a shell.
quickuitest_print_command() {
  local word
  printf ' '
  for word in "$@"; do
    printf ' %q' "$word"
  done
  printf '\n'
}

# --- the arguments --------------------------------------------------------------------------

# quickuitest_check_scenarios <option> <value>: ends the script with a usage error unless
# <value> is empty or a comma list of scenario names. <option> names where it came from.
quickuitest_check_scenarios() {
  local option="$1" value="$2"
  if [ -n "$value" ] && ! [[ "$value" =~ ^[A-Za-z0-9_-]+(,[A-Za-z0-9_-]+)*$ ]]; then
    quickuitest_usage_error "$option takes a comma list of scenario names (letters, digits, - and _), not '$value'"
  fi
}

# --- one run at a time ----------------------------------------------------------------------

QUICKUITEST_LOCK_FILE=""

# quickuitest_take_lock <file>: takes the lock file, which holds this script's pid, or ends
# the script (QUICKUITEST_EXIT_FAILED) while another run holds it. A lock whose process is
# gone (a run killed without its EXIT trap) is taken over. The folder of <file> exists. The
# script gives the lock back with quickuitest_release_lock, from its EXIT trap.
quickuitest_take_lock() {
  local file="$1"
  if ! (set -o noclobber && echo "$$" >"$file") 2>/dev/null; then
    local pid
    pid="$(cat "$file" 2>/dev/null || true)"
    if [[ "$pid" =~ ^[0-9]+$ ]] && kill -0 "$pid" 2>/dev/null; then
      quickuitest_die "$QUICKUITEST_EXIT_FAILED" "another run of this script is in progress (pid $pid, lock $file): wait for that run to end, then run this again"
    fi
    echo "$$" >"$file"
  fi
  QUICKUITEST_LOCK_FILE="$file"
}

# Gives the lock back; nothing happens without one.
quickuitest_release_lock() {
  if [ -n "$QUICKUITEST_LOCK_FILE" ]; then
    rm -f "$QUICKUITEST_LOCK_FILE"
    QUICKUITEST_LOCK_FILE=""
  fi
}

# --- running and reading a run --------------------------------------------------------------

# quickuitest_run_logged <log> <command...>: runs the command with stdout and stderr into
# the log, also live on the terminal with QUICKUITEST_VERBOSE=1, and returns its exit code.
# Call it as `quickuitest_run_logged ... || status=$?` (the script runs with errexit, which
# it leaves switched on).
quickuitest_run_logged() {
  local log="$1"
  shift
  local status=0
  if [ "${QUICKUITEST_VERBOSE:-}" = 1 ]; then
    set +e
    "$@" 2>&1 | tee "$log"
    status="${PIPESTATUS[0]}"
    set -e
  else
    # In a subshell: a signal trap that fires while the script waits here must not run with
    # the log as its output.
    ("$@") >"$log" 2>&1 || status=$?
  fi
  return "$status"
}

# quickuitest_marker <name> <log>: the last value of the marker line "<name>=<value>" in
# the log; whatever ran the program may prefix its output.
quickuitest_marker() {
  sed -n "s/.*$1=//p" "$2" | tr -d '\r' | tail -n 1
}

# quickuitest_summary_result <summary.json>: its result word, empty when the file is
# missing or has none.
quickuitest_summary_result() {
  [ -f "$1" ] || return 0
  python3 -I - "$1" <<'PY' 2>/dev/null || true
import json, sys

with open(sys.argv[1]) as f:
    value = json.load(f).get("result")
print(value if isinstance(value, str) else "")
PY
}

# quickuitest_print_summary <summary.json>: one line with the counts of the run.
quickuitest_print_summary() {
  local summary="$1"
  [ -f "$summary" ] || {
    quickuitest_warn "no summary.json in the run folder"
    return
  }
  python3 -I - "$summary" "$QUICKUITEST_TAG" <<'PY' || quickuitest_warn "summary.json could not be read"
import json, sys

with open(sys.argv[1]) as f:
    data = json.load(f)


def count(key):
    value = data.get(key)
    return value if isinstance(value, int) and not isinstance(value, bool) else "?"


ms = data.get("ms")
seconds = f"{round(ms / 1000)} s" if isinstance(ms, (int, float)) else "? s"
print(f"{sys.argv[2]}: {count('steps')} steps, {count('failed')} failed, {count('skipped')} skipped, {seconds}")
PY
}

# quickuitest_finish_run <result> <status> <log> <dest>: ends the script with the exit
# code of the run. <result> is the run's result word (may be empty), <status> the exit code
# of what ran the scenarios, <log> its log and <dest> the local run folder. 0 passed;
# QUICKUITEST_EXIT_FAILED failed, also without a result or passed with a non-zero status;
# QUICKUITEST_EXIT_NOT_READY not-ready, after the script's QUICKUITEST_NOT_READY_HOOK.
quickuitest_finish_run() {
  local result="$1" status="$2" log="$3" dest="$4"
  case "$result" in
    passed)
      if [ "$status" != 0 ]; then
        quickuitest_say "result: failed (the harness said passed, but $QUICKUITEST_PROGRAM exited $status; see $log)"
        exit "$QUICKUITEST_EXIT_FAILED"
      fi
      quickuitest_say "result: passed"
      exit 0
      ;;
    failed)
      quickuitest_say "result: failed (steps.jsonl and the pictures in $dest show where)"
      exit "$QUICKUITEST_EXIT_FAILED"
      ;;
    not-ready)
      quickuitest_say "result: not-ready"
      [ -z "${QUICKUITEST_NOT_READY_HOOK:-}" ] || "$QUICKUITEST_NOT_READY_HOOK"
      exit "$QUICKUITEST_EXIT_NOT_READY"
      ;;
    *)
      quickuitest_say "result: failed: no $QUICKUITEST_RESULT_MARKER marker in the output ($QUICKUITEST_PROGRAM exited $status). Last lines of $log:"
      tail -n 40 "$log" >&2 || true
      exit "$QUICKUITEST_EXIT_FAILED"
      ;;
  esac
}
