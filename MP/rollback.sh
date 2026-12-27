#!/bin/bash
# Safe rollback of the GTA SA MP additions. The game folder and single-player saves are untouched.
set -euo pipefail

MP_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
GAME_ROOT="$(dirname "$MP_DIR")"
GAME_DIR="$GAME_ROOT/arm-rebuilt"
SP_USER_DIR="${GTASA_SP_USER_DIR:-$HOME/.local/share/gtasa-pc}"
MP_USER_DIR="${GTASA_MP_USER_DIR:-$SP_USER_DIR/mp-user}"
PURGE=0

while [ $# -gt 0 ]; do
    case "$1" in
        --purge) PURGE=1; shift ;;
        -h|--help)
            echo "usage: $0 [--purge]"
            echo "  removes the MP build (bin/libgtamp.so, generated symbols header)"
            echo "  --purge also moves the MP user profile folder to MP/backups/"
            exit 0 ;;
        *) echo "unknown argument: $1" >&2; exit 2 ;;
    esac
done

# stop any running MP server started from this folder
if pgrep -f "$MP_DIR/server/gtamp_server.py" >/dev/null 2>&1; then
    pkill -f "$MP_DIR/server/gtamp_server.py" || true
    echo "[*] stopped running MP server"
fi

rm -f "$MP_DIR/bin/libgtamp.so" "$MP_DIR/client/gtamp_symbols.h"
echo "[*] removed MP mod build"

if [ "$PURGE" -eq 1 ] && [ -d "$MP_USER_DIR" ]; then
    ts="$(date +%Y%m%d-%H%M%S)"
    mkdir -p "$MP_DIR/backups"
    mv "$MP_USER_DIR" "$MP_DIR/backups/mp-user-$ts"
    echo "[*] moved MP user data to $MP_DIR/backups/mp-user-$ts"
fi

echo "[*] single-player mode is still available with: $GAME_ROOT/start.sh"

MANIFEST="$MP_DIR/backups/sp-manifest.sha256"
if [ -f "$MANIFEST" ]; then
    echo "[*] checking single-player files against setup manifest"
    while read -r hash path; do
        case "$path" in
            \#*|"") continue ;;
        esac
        if [ ! -f "$path" ]; then
            echo "    MISSING: $path"
        else
            now="$(sha256sum "$path" | awk '{print $1}')"
            if [ "$now" = "$hash" ]; then
                echo "    ok: $path"
            else
                echo "    CHANGED: $path"
            fi
        fi
    done < "$MANIFEST"
fi
