#!/usr/bin/env bash
# Copyright (c) 2026 qt-quick-uitest contributors
# SPDX-License-Identifier: BSD-3-Clause
#
# The example's scenarios on the Mac: builds the repo with the example
# (QUICKUITEST_BUILD_EXAMPLES, build directory build-example-macos/), runs the scenario
# program counter_scenarios and leaves the step log and the pictures in
# build-example-macos/runs/<runId>/, beside build.log (configure and build) and run.log (the
# program's whole output). The shared parts are scripts/scenario-run.sh and
# scripts/local-settings.sh of this repo; what is this app's own (the names of its
# variables and marker lines, its exit codes) is said here.
#
# It prints the run's id, where the logs are, one line with the counts of the run and the
# result.
#
# Without a window by default (the program runs offscreen unless a platform is named), so a
# run needs nobody at the Mac and takes no focus. --visible sets QT_QPA_PLATFORM=cocoa for
# the real rendering; the window must then stay in front for the whole run.
#
# Settings of this machine: QT_CMAKE names Qt's qt-cmake (default: qt-cmake on PATH), from
# the environment or from scenarios.local.env beside this script (ignored by git; template
# scenarios.env.example). COUNTER_TEST_VERBOSE=1 shows the build's and the program's output
# live.
#
# Usage:
#   examples/counter/run-scenarios.sh [--scenarios a,b] [--visible] [--dry-run]
#   examples/counter/run-scenarios.sh --help
#
# Exit codes: 0 passed, 1 failed (also a failed build, or no result marker), 2 usage error.
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"

BUILD_DIR="$ROOT/build-example-macos"
PROGRAM="$BUILD_DIR/examples/counter/counter_scenarios"
RUNS_DIR="$BUILD_DIR/runs"

LOCAL_SETTINGS="$HERE/scenarios.local.env"
SETTINGS_KEYS="QT_CMAKE QT_IOS_CMAKE QT_HOST_PATH COUNTER_TEST_IOS_DEVICE COUNTER_TEST_IOS_TEAM COUNTER_TEST_IOS_BUNDLE_ID"

# What the harness's script libraries ask the app for.
QUICKUITEST_TAG="run-scenarios"
QUICKUITEST_PROGRAM="counter_scenarios"
QUICKUITEST_RESULT_MARKER="COUNTER_TEST_RESULT"
QUICKUITEST_EXIT_FAILED=1
QUICKUITEST_EXIT_USAGE=2
# The counter is always ready; an app with a sign-in says here how its run ends without one.
QUICKUITEST_EXIT_NOT_READY=3
QUICKUITEST_VERBOSE="${COUNTER_TEST_VERBOSE:-}"
# shellcheck source=SCRIPTDIR/../../scripts/scenario-run.sh
. "$ROOT/scripts/scenario-run.sh"
# shellcheck source=SCRIPTDIR/../../scripts/local-settings.sh
. "$ROOT/scripts/local-settings.sh"

usage() {
  cat <<'EOF'
usage: examples/counter/run-scenarios.sh [--scenarios a,b] [--visible] [--dry-run]
       examples/counter/run-scenarios.sh --help

Builds the example (build-example-macos/) and runs its scenarios; the pictures,
steps.jsonl and summary.json land in build-example-macos/runs/<runId>/.

  --scenarios a,b   run only these scenarios (comma list of scenario names)
  --visible         show the window (the real rendering; it must stay in front); without
                    it the run is offscreen
  --dry-run         print the environment and the commands; never builds or starts anything

Environment (or scenarios.local.env beside this script):
  QT_CMAKE                 Qt's qt-cmake (default: qt-cmake on PATH)
  COUNTER_TEST_VERBOSE=1   show the build's and the program's output live

Exit codes: 0 passed, 1 failed, 2 usage error.
EOF
}

# --- arguments ------------------------------------------------------------------------------

SCENARIOS=""
DRY_RUN=0
VISIBLE=0

while [ $# -gt 0 ]; do
  case "$1" in
    -h | --help)
      usage
      exit 0
      ;;
    --dry-run) DRY_RUN=1 ;;
    --visible) VISIBLE=1 ;;
    --scenarios)
      [ $# -ge 2 ] || quickuitest_usage_error "$1 needs a value"
      SCENARIOS="$2"
      shift
      ;;
    --scenarios=*) SCENARIOS="${1#*=}" ;;
    *) quickuitest_usage_error "unknown argument: $1" ;;
  esac
  shift
done

quickuitest_check_scenarios --scenarios "$SCENARIOS"

quickuitest_read_settings "$LOCAL_SETTINGS" "$SETTINGS_KEYS" QT_CMAKE
QT_CMAKE="${QT_CMAKE:-qt-cmake}"

# --- the run --------------------------------------------------------------------------------

check_tools() {
  command -v "$QT_CMAKE" >/dev/null 2>&1 ||
    quickuitest_die "$QUICKUITEST_EXIT_FAILED" "no qt-cmake at '$QT_CMAKE' (QT_CMAKE names Qt's qt-cmake for macOS)"
  command -v cmake >/dev/null 2>&1 || quickuitest_die "$QUICKUITEST_EXIT_FAILED" "cmake is not on PATH"
  command -v ninja >/dev/null 2>&1 || quickuitest_die "$QUICKUITEST_EXIT_FAILED" "ninja is not on PATH"
}

# Runs the commands of a build, whose words are the arguments up to `--` and after it.
configure_and_build() {
  local configure=()
  while [ "$1" != "--" ]; do
    configure+=("$1")
    shift
  done
  shift
  "${configure[@]}" && "$@"
}

run() {
  local run_id
  run_id="$(date -u +%Y%m%d-%H%M%S)"
  local dest="$RUNS_DIR/$run_id"
  local build_log="$dest/build.log"
  local log="$dest/run.log"

  local run_env=(
    "COUNTER_TEST_RUN_ID=$run_id"
    "COUNTER_TEST_OUTPUT_DIR=$dest"
  )
  # A variable inherited from the caller's shell must not narrow the run or pick the
  # platform.
  local cmd=(env)
  if [ -n "$SCENARIOS" ]; then
    run_env+=("COUNTER_TEST_SCENARIOS=$SCENARIOS")
  else
    cmd+=(-u COUNTER_TEST_SCENARIOS)
  fi
  if [ "$VISIBLE" = 1 ]; then
    run_env+=("QT_QPA_PLATFORM=cocoa")
  else
    run_env+=("QT_QPA_PLATFORM=offscreen")
  fi
  cmd+=("${run_env[@]}" "$PROGRAM")

  local configure_cmd=("$QT_CMAKE" -S "$ROOT" -B "$BUILD_DIR" -G Ninja
    -DCMAKE_BUILD_TYPE=Debug -DQUICKUITEST_BUILD_EXAMPLES=ON)
  local build_cmd=(cmake --build "$BUILD_DIR" --target counter_scenarios)

  if [ "$DRY_RUN" = 1 ]; then
    local line
    quickuitest_say "dry run, nothing built or started"
    quickuitest_say "environment of the program:"
    for line in "${run_env[@]}"; do
      echo "  $line"
    done
    quickuitest_say "build (log $build_log):"
    quickuitest_print_command "${configure_cmd[@]}"
    quickuitest_print_command "${build_cmd[@]}"
    quickuitest_say "scenarios (log $log):"
    quickuitest_print_command "${cmd[@]}"
    quickuitest_say "results would land in $dest"
    return
  fi

  # Run ids have a resolution of one second: never write into another run's folder.
  [ ! -e "$dest" ] || quickuitest_die "$QUICKUITEST_EXIT_FAILED" "the run folder $dest exists already (another run started in the same second); run again"
  check_tools
  mkdir -p "$dest"
  quickuitest_say "run $run_id"
  quickuitest_say "building the scenario program; log: $build_log"
  local status=0
  quickuitest_run_logged "$build_log" configure_and_build "${configure_cmd[@]}" -- "${build_cmd[@]}" || status=$?
  if [ "$status" != 0 ]; then
    echo "$QUICKUITEST_TAG: the build failed (exit $status). Last lines of $build_log:" >&2
    tail -n 40 "$build_log" >&2 || true
    quickuitest_die "$QUICKUITEST_EXIT_FAILED" "the build failed (exit $status); nothing was started"
  fi
  [ -x "$PROGRAM" ] || quickuitest_die "$QUICKUITEST_EXIT_FAILED" "the build left no program at $PROGRAM"

  quickuitest_say "running the scenarios; log: $log"
  status=0
  quickuitest_run_logged "$log" "${cmd[@]}" || status=$?

  local output result
  output="$(quickuitest_marker COUNTER_TEST_OUTPUT "$log")"
  result="$(quickuitest_marker "$QUICKUITEST_RESULT_MARKER" "$log")"
  output="${output%/}"
  if [ -n "$output" ] && [ "$output" != "$dest" ]; then
    quickuitest_warn "the program names another run folder than the one it was given: $output"
  fi

  quickuitest_say "results: $dest"
  quickuitest_print_summary "$dest/summary.json"
  quickuitest_finish_run "$result" "$status" "$log" "$dest"
}

run
