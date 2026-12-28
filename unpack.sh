#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TARGET_USER="${USER:-$(id -un)}"
TARGET_HOME="${HOME:-/home/$TARGET_USER}"

GAME_PARENT="$TARGET_HOME/Documents/Apps/Games"
GAME_DEST="$GAME_PARENT/GTA-SA"
SAVE_PARENT="$TARGET_HOME/.local/share"
SAVE_DEST="$SAVE_PARENT/gtasa-pc"
LAUNCHER_PATH="$GAME_DEST/MP/launcher.sh"
DESKTOP_FILE="$TARGET_HOME/Desktop/GTA-SA-MP.desktop"

echo "Detected user: $TARGET_USER ($TARGET_HOME)"
mkdir -p "$GAME_DEST" "$SAVE_DEST" "$TARGET_HOME/Desktop"

echo "Verifying 24MB chunk checksums..."
(
  cd "$SCRIPT_DIR"
  sha256sum -c checksums.sha256
)

echo "Reassembling and unpacking game archive..."
cat "$SCRIPT_DIR"/game.part.* | xz -d | tar -C "$GAME_PARENT" -xf -

echo "Reassembling and unpacking save archive..."
cat "$SCRIPT_DIR"/saves.part.* | xz -d | tar -C "$SAVE_PARENT" -xf -

echo "Updating hardcoded paths in text/config/script files..."
OLD_PATHS=("/home/jay" "/home/jay/Documents/Apps/Games" "/home/jay/.local/share")
for old_path in "${OLD_PATHS[@]}"; do
  [[ -z "$old_path" || "$old_path" == "$TARGET_HOME" ]] && continue
  while IFS= read -r -d '' file; do
    if LC_ALL=C grep -qF "$old_path" "$file" 2>/dev/null; then
      sed -i "s|$old_path|$TARGET_HOME|g" "$file"
      echo "  Updated ($old_path): $file"
    fi
  done < <(find "$GAME_DEST" "$SAVE_DEST" -type f -size -2M -print0)
done

if [[ -f "$LAUNCHER_PATH" ]]; then
  chmod +x "$LAUNCHER_PATH"
else
  echo "Warning: Launcher not found at $LAUNCHER_PATH" >&2
fi

cat <<DESKTOP_EOF > "$DESKTOP_FILE"
[Desktop Entry]
Type=Application
Name=GTA-SA MP
Comment=Launch GTA-SA Multiplayer
Exec=$LAUNCHER_PATH
Path=$GAME_DEST/MP
Terminal=true
Categories=Game;
DESKTOP_EOF

chmod +x "$DESKTOP_FILE"
gio set "$DESKTOP_FILE" metadata::trusted true 2>/dev/null || true

echo "Running dependency setup..."
sudo apt update && sudo apt upgrade -y
sudo apt install -y wget curl cabextract 7zip wine-wow64

echo "Launching $LAUNCHER_PATH ..."
if [[ -x "$LAUNCHER_PATH" ]]; then
  exec "$LAUNCHER_PATH"
fi
