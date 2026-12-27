#!/bin/bash
# Start the GTA SA multiplayer relay server (standalone or used by the host mode).
set -euo pipefail

MP_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
mkdir -p "$MP_DIR/logs"
# --host :: = dual-stack IPv4+IPv6 (fallback 0.0.0.0); use --host 0.0.0.0 for IPv4 only

HOST="::"
PORT="7777"
LOG="$MP_DIR/logs/server.log"

while [ $# -gt 0 ]; do
    case "$1" in
        --host) HOST="$2"; shift 2 ;;
        --port) PORT="$2"; shift 2 ;;
        --log)  LOG="$2"; shift 2 ;;
        -h|--help)
            echo "usage: $0 [--host ::] [--port 7777] [--log FILE]"
            exit 0 ;;
        *) echo "unknown argument: $1" >&2; exit 2 ;;
    esac
done

exec python3 -u "$MP_DIR/server/gtamp_server.py" --host "$HOST" --port "$PORT" --log "$LOG"
