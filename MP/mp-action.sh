#!/bin/bash
# Send a gameplay action to the running MP game (same mod library as drop-money.sh).
# Usage: ./mp-action.sh <recruit N | enemy N | loot | clear | heli | tank | armor N | tyres | reinforce> [--user-dir DIR]
set -euo pipefail

MP_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
WANT_DIR="${GTAMP_DROP_USER_DIR:-}"

if [ $# -lt 1 ]; then
    echo "usage: $0 <recruit N | enemy N | loot | clear | heli | tank | stdheli | probe | die | bust | armor 1-3 | tyres | reinforce> [--user-dir DIR]" >&2
    exit 2
fi

CMD="$1"; shift
AMOUNT="0"
case "$CMD" in
    recruit|enemy|armor) AMOUNT="${1:-1}"; [ $# -gt 0 ] && shift ;;
    loot|clear|heli|tank|stdheli|probe|die|bust|tyres|reinforce) AMOUNT="0" ;;
    *) echo "error: unknown action '$CMD'" >&2; exit 2 ;;
esac
case "$AMOUNT" in
    ''|*[!0-9]*) echo "error: count must be a positive integer" >&2; exit 2 ;;
esac
AMOUNT=$((10#$AMOUNT))
if [ "$CMD" = "armor" ] && { [ "$AMOUNT" -lt 1 ] || [ "$AMOUNT" -gt 3 ]; }; then
    echo "error: armor level must be 1, 2 or 3" >&2
    exit 2
fi

while [ $# -gt 0 ]; do
    case "$1" in
        --user-dir) WANT_DIR="$2"; shift 2 ;;
        -h|--help) echo "usage: $0 <recruit N | enemy N | loot | clear | heli | tank | stdheli | probe | die | bust | armor 1-3 | tyres | reinforce> [--user-dir DIR]"; exit 0 ;;
        *) echo "error: unknown argument: $1" >&2; exit 2 ;;
    esac
done

PIDS="$(pgrep -x gta_sa || true)"
if [ -z "$PIDS" ]; then
    echo "error: gta_sa is not running. Start the MP game first (launcher.sh host / join or start-mp.sh)." >&2
    exit 1
fi

TARGET_PID=""; TARGET_DIR=""; NON_MP_PID=""
for pid in $PIDS; do
    [ -r "/proc/$pid/environ" ] || continue
    environ="$(tr '\0' '\n' < "/proc/$pid/environ" 2>/dev/null || true)"
    udir="$(printf '%s\n' "$environ" | sed -n 's/^GTASA_USER_DIR=//p' | head -1)"
    preload="$(printf '%s\n' "$environ" | sed -n 's/^LD_PRELOAD=//p' | head -1)"
    maps="$(cat "/proc/$pid/maps" 2>/dev/null || true)"
    if [ -n "$WANT_DIR" ]; then
        if [ "$udir" = "$WANT_DIR" ]; then TARGET_PID="$pid"; TARGET_DIR="$udir"; break; fi
        continue
    fi
    if printf '%s\n' "$preload" | grep -q "libgtamp.so" || printf '%s\n' "$maps" | grep -q "libgtamp.so"; then
        TARGET_PID="$pid"
        TARGET_DIR="${udir:-$HOME/.local/share/gtasa-pc/mp-user}"
        break
    fi
    [ -z "$NON_MP_PID" ] && NON_MP_PID="$pid"
done

if [ -z "$TARGET_PID" ]; then
    if [ -n "$WANT_DIR" ]; then
        echo "error: no running gta_sa process uses GTASA_USER_DIR=$WANT_DIR" >&2
    elif [ -n "$NON_MP_PID" ]; then
        echo "error: gta_sa (pid $NON_MP_PID) is not running in MP mode (libgtamp.so not loaded)." >&2
    else
        echo "error: could not inspect any gta_sa process" >&2
    fi
    exit 1
fi

USER_DIR="$TARGET_DIR"
[ -d "$USER_DIR" ] || { echo "error: MP user dir not found: $USER_DIR" >&2; exit 1; }

CMD_FILE="$USER_DIR/gtamp_action.cmd"
RESULT_FILE="$USER_DIR/gtamp_action.result"
TOKEN="$(date +%s%N 2>/dev/null || printf '%s' "$$")-$$"
rm -f "$RESULT_FILE"
TMP_CMD="$USER_DIR/.gtamp_action.cmd.$$"
printf '%s %s none %s\n' "$CMD" "$AMOUNT" "$TOKEN" > "$TMP_CMD"
mv -f "$TMP_CMD" "$CMD_FILE"

RESULT=""
for _ in $(seq 1 50); do
    if [ -f "$RESULT_FILE" ]; then
        maybe="$(cat "$RESULT_FILE" 2>/dev/null || true)"
        case " $maybe " in
            *" $TOKEN"*) RESULT="$maybe"; break ;;
        esac
    fi
    sleep 0.1
done

if [ -z "$RESULT" ]; then
    echo "Notice: the game has not processed the action yet (window minimized/occluded or old mod library)."
    echo "        Queued at: $CMD_FILE"
    echo "        Focus the GTA SA game window; check $RESULT_FILE or $MP_DIR/logs/client.log."
    exit 0
fi

read -r status rest <<< "$RESULT"
if [ "$status" = "ok" ]; then
    echo "OK: $rest"
    exit 0
fi
echo "error: mod refused action: ${rest:-unknown}" >&2
exit 1
