#!/bin/bash
# GTA SA launcher: single-player or multiplayer (host / join / server), plus setup and rollback.
set -uo pipefail

MP_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
GAME_ROOT="$(dirname "$MP_DIR")"

prompt() {
    local label="$1" def="$2" var
    read -r -p "$label [$def]: " var || true
    printf '%s' "${var:-$def}"
}

start_host() {
    local port name
    port="$(prompt 'Port' '7777')"
    name="$(prompt 'Player name' "${USER:-player}")"
    "$MP_DIR/start-server.sh" --port "$port" --log "$MP_DIR/logs/server.log" &
    local spid=$!
    sleep 0.7
    local rc=0
    GTAMP_HOST="127.0.0.1" GTAMP_PORT="$port" GTAMP_NAME="$name" "$MP_DIR/start-mp.sh" || rc=$?
    kill "$spid" 2>/dev/null || true
    wait "$spid" 2>/dev/null || true
    return "$rc"
}

start_join() {
    local host port name
    host="$(prompt 'Server address' '127.0.0.1')"
    port="$(prompt 'Port' '7777')"
    name="$(prompt 'Player name' "${USER:-player}")"
    GTAMP_HOST="$host" GTAMP_PORT="$port" GTAMP_NAME="$name" "$MP_DIR/start-mp.sh"
}

menu() {
    while true; do
        echo
        echo "=============================================="
        echo " GTA: San Andreas Launcher"
        echo "=============================================="
        echo " 1) Single Player (original start.sh)"
        echo " 2) Multiplayer: Host game (server + play)"
        echo " 3) Multiplayer: Join game"
        echo " 4) Multiplayer: Start server only"
        echo " 5) Setup / rebuild MP mod"
        echo " 6) Drop \$10,000 cash pickup near property (running MP game)"
        echo " 7) Recruit 5 green Grove gang members (spawns purple Ballas enemies)"
        echo " 8) Spawn 5 purple Ballas enemies"
        echo " 9) Spawn armed Hunter helicopter near player"
        echo " 10) Rollback MP changes"
        echo " 0) Quit"
        local choice
        read -r -p "Choose: " choice || return 0
        case "$choice" in
            1) "$GAME_ROOT/start.sh" ;;
            2) start_host ;;
            3) start_join ;;
            4) "$MP_DIR/start-server.sh" ;;
            5) "$MP_DIR/setup.sh" ;;
            6) "$MP_DIR/drop-money.sh" 10000 ;;
            7) "$MP_DIR/mp-action.sh" recruit 5 ;;
            8) "$MP_DIR/mp-action.sh" enemy 5 ;;
            9) "$MP_DIR/mp-action.sh" heli ;;
            10) "$MP_DIR/rollback.sh" ;;
            0|q|Q) return 0 ;;
            *) echo "invalid choice" ;;
        esac
    done
}

case "${1:-}" in
    sp) shift; exec "$GAME_ROOT/start.sh" "$@" ;;
    host) shift; start_host ;;
    join) shift; start_join ;;
    server) shift; exec "$MP_DIR/start-server.sh" "$@" ;;
    setup) shift; exec "$MP_DIR/setup.sh" "$@" ;;
    drop|drop-money) shift; exec "$MP_DIR/drop-money.sh" "$@" ;;
    recruit) shift; exec "$MP_DIR/mp-action.sh" recruit "${1:-5}" ;;
    enemy|enemies) shift; exec "$MP_DIR/mp-action.sh" enemy "${1:-5}" ;;
    loot) shift; exec "$MP_DIR/mp-action.sh" loot ;;
    heli) shift; exec "$MP_DIR/mp-action.sh" heli ;;
    action) shift; exec "$MP_DIR/mp-action.sh" "$@" ;;
    rollback) shift; exec "$MP_DIR/rollback.sh" "$@" ;;
    "") menu ;;
    *)
        echo "usage: $0 [sp|host|join|server|setup|drop|recruit|enemy|loot|heli|action|rollback]"
        exit 2 ;;
esac
