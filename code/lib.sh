#!/usr/bin/env bash
RST_OK=0
RST_INVALID_PARAMETER=1
RST_FILE_NOT_FOUND=2
RST_MALFORMED_FILE=3
RST_INVALID_ORDER=4
RST_RESOURCE_UNAVAILABLE=5
RST_ALLOC_FAILURE=6
RST_SYSTEM_ERROR=7

die() {
    local code="$1"
    shift
    printf 'error(%d): %s\n' "$code" "$*" >&2
    exit "$code"
}

is_uint() {
    [[ "$1" =~ ^[0-9]+$ ]]
}

is_positive_int() {
    [[ "$1" =~ ^[0-9]+$ ]] && [ "$1" -gt 0 ]
}

is_positive_number() {
    [[ "$1" =~ ^[0-9]+([.][0-9]+)?$ ]] && [[ "$1" != 0 && "$1" != 0.0 ]]
}

to_param_name() {
    local raw="${1#--}"
    raw="${raw%%=*}"
    printf '%s' "${raw//-/_}" | tr '[:lower:]' '[:upper:]'
}
