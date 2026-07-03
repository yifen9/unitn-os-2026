#!/usr/bin/env bash
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$HERE/lib.sh"

PID_FILE="/tmp/restaurant.pid"

[ -f "$PID_FILE" ] || die "$RST_FILE_NOT_FOUND" "pid file not found: $PID_FILE"

PID="$(cat "$PID_FILE")"
is_positive_int "$PID" || die "$RST_MALFORMED_FILE" "invalid pid: $PID"

kill -0 "$PID" 2>/dev/null || die "$RST_SYSTEM_ERROR" "process $PID not running"

kill -USR1 "$PID"
