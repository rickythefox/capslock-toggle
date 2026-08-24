#!/bin/sh
set -eu

BIN=./bin/capslock

fail() {
    printf 'FAIL: %s\n' "$*" >&2
    exit 1
}

check_usage() {
    rc=0
    err=$("$BIN" "$@" 2>&1 >/dev/null) || rc=$?
    if [ "$rc" -ne 1 ]; then
        fail "expected exit 1 from: $BIN $*"
    fi
    if [ "$err" != "usage: capslock [on|off|status]" ]; then
        fail "bad usage from: $BIN $* (got: $err)"
    fi
}

if [ ! -x "$BIN" ]; then
    fail "missing $BIN"
fi

check_usage foo
check_usage on off
check_usage --help
check_usage ON
check_usage status extra

printf 'ok\n'
