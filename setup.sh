#!/bin/bash
# (c) J~Net 2026
#
# ./setup.sh
sudo apt update && sudo apt upgrade -y
sudo apt install -y wget curl cabextract 7zip

cd "$HOME/wine-wow64-src" || exit 1
curl -L -o "wine-11.23-staging-amd64-wow64.tar.xz" \
  "https://github.com/Kron4ek/Wine-Builds/releases/download/11.23/wine-11.23-staging-amd64-wow64.tar.xz"
tar -xf "$HOME/wine-wow64-src/wine-11.23-staging-amd64-wow64.tar.xz" -C "$HOME/wine-wow64" --strip-components=1
ls -la "$HOME/wine-wow64/bin/wine" "$HOME/wine-wow64/bin/wine64"

WINE_BIN="$HOME/wine-wow64/bin/wine"
export WINEPREFIX="$HOME/.wine-gtasa-wow64"

mkdir -p "$WINEPREFIX"
mkdir -p "/run/media/jay/SSD/Games/GTA San Andreas"

box64 "$WINE_BIN" wineboot -u

cd "/run/media/jay/SSD/Torrent-Downloads/GTA San Andreas v1.0 [Build 459558] Repack Team-LiL" || exit 1
box64 "$WINE_BIN" setup.exe
