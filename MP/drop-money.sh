#!/bin/bash
# Drop a cash pickup (default $10,000) near the for-sale property marker in the running MP game.
# Works with games launched through start-mp.sh / launcher (Host or Join); the mod must be built first.
set -euo pipefail

MP_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
AMOUNT="10000"
MODE="property"
WANT_DIR="${GTAMP_DROP_USER_DIR:-}"

usage() {
    echo "usage: $0 [amount] [--near-player] [--user-dir DIR]"
    echo "  amount         cash to drop (default 10000); given exactly to the pickup"
    echo "  --near-player  drop next to the player instead of the nearest for-sale property marker"
    echo "  --user-dir DIR target a specific MP user dir (default: from the running gta_sa process)"
}

while [ $# -gt 0 ]; do
    case "$1" in
        --near-player) MODE="player"; shift ;;
        --user-dir) WANT_DIR="$2"; shift 2 ;;
        -h|--help) usage; exit 0 ;;
        -*) echo "error: unknown option: $1" >&2; usage >&2; exit 2 ;;
        *)
            if [ "$AMOUNT" != "10000" ]; then
                echo "error: only one amount may be given" >&2
                exit 2
            fi
            AMOUNT="$1"
            shift ;;
    esac
done

case "$AMOUNT" in
    ''|*[!0-9]*) echo "error: amount must be a positive integer" >&2; exit 2 ;;
esac
AMOUNT=$((10#$AMOUNT))
if [ "$AMOUNT" -lt 1 ] || [ "$AMOUNT" -gt 100000000 ]; then
    echo "error: amount must be between 1 and 100000000" >&2
    exit 2
fi

# Locate the running gta_sa process and the MP user dir it was launched with.
PIDS="$(pgrep -x gta_sa || true)"
if [ -z "$PIDS" ]; then
    echo "error: gta_sa is not running. Start the game in MP mode first (launcher.sh host / join or start-mp.sh)." >&2
    exit 1
fi

TARGET_PID=""
TARGET_DIR=""
NON_MP_PID=""

for pid in $PIDS; do
    if [ ! -r "/proc/$pid/environ" ]; then
        continue
    fi
    environ="$(tr '\0' '\n' < "/proc/$pid/environ" 2>/dev/null || true)"
    udir="$(printf '%s\n' "$environ" | sed -n 's/^GTASA_USER_DIR=//p' | head -1)"
    preload="$(printf '%s\n' "$environ" | sed -n 's/^LD_PRELOAD=//p' | head -1)"
    maps="$(cat "/proc/$pid/maps" 2>/dev/null || true)"

    if [ -n "$WANT_DIR" ]; then
        if [ "$udir" = "$WANT_DIR" ]; then
            TARGET_PID="$pid"
            TARGET_DIR="$udir"
            break
        fi
        continue
    fi

    if printf '%s\n' "$preload" | grep -q "libgtamp.so" || printf '%s\n' "$maps" | grep -q "libgtamp.so"; then
        TARGET_PID="$pid"
        TARGET_DIR="${udir:-$HOME/.local/share/gtasa-pc/mp-user}"
        break
    fi
    if [ -z "$NON_MP_PID" ]; then
        NON_MP_PID="$pid"
    fi
done

if [ -z "$TARGET_PID" ]; then
    if [ -n "$WANT_DIR" ]; then
        echo "error: no running gta_sa process uses GTASA_USER_DIR=$WANT_DIR" >&2
    elif [ -n "$NON_MP_PID" ]; then
        echo "error: gta_sa (pid $NON_MP_PID) is not running in MP mode (libgtamp.so not loaded)." >&2
        echo "       Launch through launcher.sh (Host/Join) or start-mp.sh." >&2
    else
        echo "error: could not inspect any gta_sa process" >&2
    fi
    exit 1
fi

if [ -z "$WANT_DIR" ] && ! (tr '\0' '\n' < "/proc/$TARGET_PID/environ" 2>/dev/null | grep -q "libgtamp.so" || grep -q "libgtamp.so" "/proc/$TARGET_PID/maps" 2>/dev/null); then
    echo "error: gta_sa (pid $TARGET_PID) does not have libgtamp.so loaded" >&2
    exit 1
fi

USER_DIR="$TARGET_DIR"
if [ ! -d "$USER_DIR" ]; then
    echo "error: MP user dir not found: $USER_DIR" >&2
    exit 1
fi

CMD_FILE="$USER_DIR/gtamp_drop.cmd"
RESULT_FILE="$USER_DIR/gtamp_drop.result"
TOKEN="$(date +%s%N 2>/dev/null || printf '%s' "$$")-$$"
TOKEN="${TOKEN// /}"

# Ask the mod to perform the drop (atomic rename into place so the mod never sees a partial file).
rm -f "$RESULT_FILE"
TMP_CMD="$USER_DIR/.gtamp_drop.cmd.$$"
printf 'drop %s %s %s\n' "$AMOUNT" "$MODE" "$TOKEN" > "$TMP_CMD"
mv -f "$TMP_CMD" "$CMD_FILE"

RESULT=""
for _ in $(seq 1 50); do
    if [ -f "$RESULT_FILE" ]; then
        maybe="$(cat "$RESULT_FILE" 2>/dev/null || true)"
        case " $maybe " in
            *" $TOKEN"*)
                RESULT="$maybe"
                break ;;
        esac
    fi
    sleep 0.1
done

if [ -z "$RESULT" ]; then
    echo "Notice: the game has not processed the request yet (its window may be minimized/occluded,"
    echo "        so the render loop is paused, or the old mod library is still loaded)."
    echo "        The request is QUEUED at: $CMD_FILE"
    echo "        Switch to/focus the GTA SA game window and it will drop the pickup as soon as it renders."
    echo "        Check $RESULT_FILE or $MP_DIR/logs/client.log for the result."
    echo "        If it still never responds, save/quit and relaunch MP so the new libgtamp.so is loaded."
    exit 0
fi

read -r status r_amount r_where r_x r_y r_z r_index r_token <<< "$RESULT"
if [ "${status:-}" = "ok" ]; then
    echo "OK: dropped \$${r_amount} cash pickup near ${r_where} at (${r_x}, ${r_y}, ${r_z}) [pickup #${r_index}]"
    echo "Walk over the cash pickup in game to collect exactly \$${r_amount}."
    exit 0
fi

reason="${r_amount:-unknown}"
echo "error: mod refused drop request: $reason" >&2
case "$reason" in
    not_in_game) echo "       Load into the game world (Load Game / New Game) and try again." >&2 ;;
    no_free_pickup_slot) echo "       The game's pickup pool is full; move away and retry or reload the save." >&2 ;;
esac
exit 1
