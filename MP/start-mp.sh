#!/bin/bash
# Launch GTA SA in multiplayer mode using the LD_PRELOAD mod.
# The original game folder and the single-player save folder are not modified.
set -euo pipefail

MP_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
GAME_ROOT="$(dirname "$MP_DIR")"
GAME_DIR="$GAME_ROOT/arm-rebuilt"
GAME_BIN="$GAME_DIR/gta_sa"
SP_USER_DIR="${GTASA_SP_USER_DIR:-$HOME/.local/share/gtasa-pc}"
MP_USER_DIR="${GTASA_MP_USER_DIR:-$SP_USER_DIR/mp-user}"

HOST="${GTAMP_HOST:-127.0.0.1}"
PORT="${GTAMP_PORT:-7777}"
NAME="${GTAMP_NAME:-${USER:-player}}"

while [ $# -gt 0 ]; do
    case "$1" in
        --host) HOST="$2"; shift 2 ;;
        --port) PORT="$2"; shift 2 ;;
        --name) NAME="$2"; shift 2 ;;
        -h|--help)
            echo "usage: $0 [--host HOST] [--port PORT] [--name NAME]"
            exit 0 ;;
        *) break ;;
    esac
done

if [ ! -f "$MP_DIR/bin/libgtamp.so" ] || [ ! -f "$MP_DIR/client/gtamp_symbols.h" ]; then
    echo "[*] MP mod not built yet, running setup..."
    "$MP_DIR/setup.sh"
fi

mkdir -p "$MP_USER_DIR" "$MP_DIR/logs"

# MP profile is seeded from the single-player save (copy only, SP save is never touched)
if ! ls "$MP_USER_DIR"/GTASAsf[1-8].b >/dev/null 2>&1; then
    seed=""
    for f in "$SP_USER_DIR"/GTASAsf*.b; do
        if [ -f "$f" ]; then seed="$f"; break; fi
    done
    if [ -n "$seed" ]; then
        cp -p "$seed" "$MP_USER_DIR/GTASAsf1.b"
        echo "[*] MP profile seeded from single-player save: $seed -> $MP_USER_DIR/GTASAsf1.b"
    else
        echo "[*] no single-player save found: a default MP profile will be created in-game"
    fi
fi

# carry over video/control settings only if the MP user dir has none
for f in settings.ini gta_sa.set; do
    if [ ! -f "$MP_USER_DIR/$f" ] && [ -f "$SP_USER_DIR/$f" ]; then
        cp -p "$SP_USER_DIR/$f" "$MP_USER_DIR/$f"
    fi
done

echo "[*] starting multiplayer: name=$NAME server=$HOST:$PORT"
echo "[*] MP user dir: $MP_USER_DIR (this is where GTASAsf1.b / mp_profile.json are kept)"
echo "[*] in game choose LOAD GAME -> slot 1 (your MP profile) to spawn as your saved character."

cd "$GAME_DIR"
chmod +x "$GAME_BIN" 2>/dev/null || true

PRELOAD="$MP_DIR/bin/libgtamp.so${LD_PRELOAD:+:$LD_PRELOAD}"
export LD_PRELOAD="$PRELOAD"
export GTASA_USER_DIR="$MP_USER_DIR"
export GTAMP_HOST="$HOST"
export GTAMP_PORT="$PORT"
export GTAMP_NAME="$NAME"
export GTAMP_HELIPADS="${GTAMP_HELIPADS:-$MP_DIR/helipads.txt}"
export GTAMP_CARPARKS="${GTAMP_CARPARKS:-$MP_DIR/carpark_roofs.txt}"
export GTAMP_CHURCHES="${GTAMP_CHURCHES:-$MP_DIR/churches.txt}"
export GTAMP_POLICE_GARAGES="${GTAMP_POLICE_GARAGES:-$MP_DIR/police_garages.txt}"
export GTAMP_BIG_OPEN_SPACES="${GTAMP_BIG_OPEN_SPACES:-$MP_DIR/big_open_spaces.txt}"
export SDL_VIDEODRIVER="${SDL_VIDEODRIVER:-wayland}"

LOG="$MP_DIR/logs/client.log"
set +e
./gta_sa "$@" 2>&1 | tee -a "$LOG"
status=${PIPESTATUS[0]}
set -e
exit "$status"
