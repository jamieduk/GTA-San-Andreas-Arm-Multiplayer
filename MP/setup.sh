#!/bin/bash
# GTA SA MP setup: builds the LD_PRELOAD mod against the existing arm-rebuilt game binary.
# It never modifies the game binary or the single-player save folder.
set -euo pipefail

MP_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
GAME_ROOT="$(dirname "$MP_DIR")"
GAME_DIR="$GAME_ROOT/arm-rebuilt"
GAME_BIN="$GAME_DIR/gta_sa"
SP_USER_DIR="${GTASA_SP_USER_DIR:-$HOME/.local/share/gtasa-pc}"

if [ ! -x "$GAME_BIN" ]; then
    echo "error: game binary not found at $GAME_BIN" >&2
    exit 1
fi

for tool in g++ python3 nm; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        echo "error: required tool '$tool' is not installed" >&2
        exit 1
    fi
done

mkdir -p "$MP_DIR/bin" "$MP_DIR/logs" "$MP_DIR/backups" "$MP_DIR/client"

echo "[*] generating symbol table from $GAME_BIN"
python3 "$MP_DIR/client/gen_symbols.py" "$GAME_BIN" "$MP_DIR/client/gtamp_symbols.h"

echo "[*] building libgtamp.so (aarch64)"
# build to a new file and rename over the old one so a currently running game
# keeps its already-mapped old library instead of seeing a truncated file
BUILD_OUT="$MP_DIR/bin/libgtamp.so.new"
g++ -O2 -std=gnu++11 -fPIC -shared -pthread \
    -o "$BUILD_OUT" "$MP_DIR/client/gtamp_mod.cpp" -ldl
mv -f "$BUILD_OUT" "$MP_DIR/bin/libgtamp.so"

chmod +x "$MP_DIR/launcher.sh" "$MP_DIR/setup.sh" "$MP_DIR/rollback.sh" \
         "$MP_DIR/start-server.sh" "$MP_DIR/start-mp.sh" "$MP_DIR/drop-money.sh" \
         "$MP_DIR/mp-action.sh" "$MP_DIR/server/gtamp_server.py"

# record single-player files for rollback verification (read-only)
if [ ! -f "$MP_DIR/backups/sp-manifest.sha256" ]; then
    {
        echo "# recorded by MP/setup.sh: single-player files are not modified by the MP mod"
        [ -f "$GAME_BIN" ] && sha256sum "$GAME_BIN"
        [ -f "$GAME_ROOT/start.sh" ] && sha256sum "$GAME_ROOT/start.sh"
        [ -d "$SP_USER_DIR" ] && find "$SP_USER_DIR" -maxdepth 1 -type f -name 'GTASAsf*.b' -print0 | sort -z | xargs -0 -r sha256sum
    } > "$MP_DIR/backups/sp-manifest.sha256"
fi

echo "[ok] MP mod built: $MP_DIR/bin/libgtamp.so"
echo "     single-player files untouched. Use $MP_DIR/launcher.sh"
