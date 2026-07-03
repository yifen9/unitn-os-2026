#!/usr/bin/env bash
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$HERE/lib.sh"

ENV_FILE="$HERE/.env"
declare -a OVERRIDES=()

for arg in "$@"; do
    case "$arg" in
        --env-file=*)
            ENV_FILE="${arg#*=}"
            ;;
        --*=*)
            OVERRIDES+=("$arg")
            ;;
        *)
            die "$RST_INVALID_PARAMETER" "unrecognized argument: $arg"
            ;;
    esac
done

[ -f "$ENV_FILE" ] || die "$RST_FILE_NOT_FOUND" "env file not found: $ENV_FILE"
[ -r "$ENV_FILE" ] || die "$RST_FILE_NOT_FOUND" "env file not readable: $ENV_FILE"

while IFS= read -r line || [ -n "$line" ]; do
    [ -z "$line" ] && continue
    if [[ "$line" =~ ^[A-Za-z_][A-Za-z0-9_]*=.*$ ]]; then
        key="${line%%=*}"
        value="${line#*=}"
        export "$key=$value"
    else
        die "$RST_MALFORMED_FILE" "invalid env line: $line"
    fi
done < "$ENV_FILE"

for override in "${OVERRIDES[@]}"; do
    name="$(to_param_name "$override")"
    value="${override#*=}"
    export "$name=$value"
done

REQUIRED=(NUM_COOKS NUM_WAITERS MAX_CUSTOMERS TOTAL_CUSTOMERS MENU_FILE RESOURCES_FILE GAME_SPEED RANDOM_SEED)
for name in "${REQUIRED[@]}"; do
    if [ -z "${!name:-}" ]; then
        die "$RST_INVALID_PARAMETER" "missing required parameter: $name"
    fi
done

for name in NUM_COOKS NUM_WAITERS MAX_CUSTOMERS TOTAL_CUSTOMERS; do
    is_positive_int "${!name}" || die "$RST_INVALID_PARAMETER" "$name must be a positive integer: ${!name}"
done
is_positive_number "$GAME_SPEED" || die "$RST_INVALID_PARAMETER" "GAME_SPEED must be a positive number: $GAME_SPEED"
is_uint "$RANDOM_SEED" || die "$RST_INVALID_PARAMETER" "RANDOM_SEED must be a non-negative integer: $RANDOM_SEED"

resolve_path() {
    case "$1" in
        /*) printf '%s' "$1" ;;
        *) printf '%s/%s' "$HERE" "$1" ;;
    esac
}

MENU_PATH="$(resolve_path "$MENU_FILE")"
RESOURCES_PATH="$(resolve_path "$RESOURCES_FILE")"

[ -r "$MENU_PATH" ] || die "$RST_FILE_NOT_FOUND" "menu file not readable: $MENU_PATH"
[ -r "$RESOURCES_PATH" ] || die "$RST_FILE_NOT_FOUND" "resources file not readable: $RESOURCES_PATH"

validate_menu() {
    local file="$1"
    local header
    IFS= read -r header < "$file"
    [ "$header" = "name,price,time,requirements" ] || die "$RST_MALFORMED_FILE" "bad menu header"
    local count=0
    while IFS=',' read -r name price time requirements || [ -n "$name" ]; do
        count=$((count + 1))
        [ -n "$name" ] || die "$RST_MALFORMED_FILE" "menu row $count: empty name"
        is_positive_int "$price" || die "$RST_MALFORMED_FILE" "menu row $count: bad price"
        is_positive_int "$time" || die "$RST_MALFORMED_FILE" "menu row $count: bad time"
        [ -n "$requirements" ] || die "$RST_MALFORMED_FILE" "menu row $count: empty requirements"
    done < <(tail -n +2 "$file")
    [ "$count" -gt 0 ] || die "$RST_MALFORMED_FILE" "menu has no rows"
}

validate_resources() {
    local file="$1"
    local header
    IFS= read -r header < "$file"
    [ "$header" = "resource,quantity,clean_time" ] || die "$RST_MALFORMED_FILE" "bad resources header"
    local count=0
    while IFS=',' read -r resource quantity clean_time || [ -n "$resource" ]; do
        count=$((count + 1))
        [ -n "$resource" ] || die "$RST_MALFORMED_FILE" "resources row $count: empty name"
        is_positive_int "$quantity" || die "$RST_MALFORMED_FILE" "resources row $count: bad quantity"
        is_uint "$clean_time" || die "$RST_MALFORMED_FILE" "resources row $count: bad clean_time"
    done < <(tail -n +2 "$file")
    [ "$count" -gt 0 ] || die "$RST_MALFORMED_FILE" "resources has no rows"
}

validate_menu "$MENU_PATH"
validate_resources "$RESOURCES_PATH"

export MENU_FILE="$MENU_PATH"
export RESOURCES_FILE="$RESOURCES_PATH"

BIN="$HERE/restaurant"
[ -x "$BIN" ] || die "$RST_SYSTEM_ERROR" "binary not built: $BIN"

exec "$BIN"
