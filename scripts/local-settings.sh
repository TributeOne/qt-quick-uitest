# shellcheck shell=bash
# Copyright (c) 2026 qt-quick-uitest contributors
# SPDX-License-Identifier: BSD-3-Clause
#
# The reader of an app's local settings file: the values of one machine or one account (the
# signing team id, a device id), which git ignores and no script holds.
#
# Sourced by an app's start script. It runs nothing: it defines the function
# quickuitest_read_settings, which prints only warnings, on stderr, each prefixed with the
# script's tag (QUICKUITEST_TAG). Bash 3.2 compatible (the Mac's /bin/bash).
#
# The file is data, never code: it is read line by line as KEY=value and never sourced,
# evaluated or executed.

# quickuitest_read_settings <file> <known keys> [key...]
#
# Sets each requested key found in <file> as an exported shell variable, unless the
# environment already holds a non-empty value for it (the environment wins). <known keys> is
# every key the file may hold, separated by spaces: a key outside it is a typo and gets a
# warning; a known key the caller did not ask for is skipped silently (several scripts may
# read one file). Blank lines and lines starting with # are skipped; whitespace around the
# key and the value is trimmed; one pair of surrounding double or single quotes around the
# value is removed. A malformed line or an unknown key gets a warning that names the line
# number, never the value, and is skipped. A missing file is not an error: the caller checks
# for the keys it needs.
quickuitest_read_settings() {
  local file="$1" known_keys="$2"
  shift 2
  [ -f "$file" ] || return 0

  local line key value number=0 known wanted
  while IFS= read -r line || [ -n "$line" ]; do
    number=$((number + 1))
    line="${line%$'\r'}"
    # Trim surrounding whitespace.
    line="${line#"${line%%[![:space:]]*}"}"
    line="${line%"${line##*[![:space:]]}"}"
    case "$line" in
      '' | '#'*) continue ;;
    esac
    if [[ "$line" != *=* ]]; then
      echo "$QUICKUITEST_TAG: warning: $file line $number is not KEY=value; skipped" >&2
      continue
    fi
    key="${line%%=*}"
    value="${line#*=}"
    key="${key%"${key##*[![:space:]]}"}"
    value="${value#"${value%%[![:space:]]*}"}"
    if ! [[ "$key" =~ ^[A-Za-z_][A-Za-z0-9_]*$ ]]; then
      echo "$QUICKUITEST_TAG: warning: $file line $number has no valid key before '='; skipped" >&2
      continue
    fi
    if [ "${#value}" -ge 2 ]; then
      case "$value" in
        \"*\" | \'*\') value="${value:1:${#value}-2}" ;;
      esac
    fi

    known=0
    for wanted in $known_keys; do
      [ "$wanted" = "$key" ] && known=1
    done
    if [ "$known" = 0 ]; then
      echo "$QUICKUITEST_TAG: warning: $file line $number: unknown key $key; skipped" >&2
      continue
    fi

    for wanted in "$@"; do
      [ "$wanted" = "$key" ] || continue
      # The environment wins; printf -v assigns the text as it is, nothing in it is run.
      if [ -z "${!key:-}" ]; then
        printf -v "$key" '%s' "$value"
        # shellcheck disable=SC2163 # exports the variable named by $key
        export "$key"
      fi
    done
  done <"$file"
}
