#!/usr/bin/env bash

set -euo pipefail

TARGET_USER="${SUDO_USER:-$(id -un)}"
TARGET_GROUP="$(id -gn "$TARGET_USER")"
USER_HOME="$(getent passwd "$TARGET_USER" | cut -d: -f6)"

if [[ -z "$USER_HOME" || ! -d "$USER_HOME" ]]; then
    echo "Unable to resolve the home directory for $TARGET_USER" >&2
    exit 1
fi

if ! command -v openroom >/dev/null 2>&1; then
    echo "Install the OpenRoom package before enabling kiosk autostart." >&2
    exit 1
fi

AUTOSTART_DIR="$USER_HOME/.config/autostart"
AUTOSTART_FILE="$AUTOSTART_DIR/openroom.desktop"

install -d -m 0755 -o "$TARGET_USER" -g "$TARGET_GROUP" "$AUTOSTART_DIR"

temp_file="$(mktemp)"
trap 'rm -f -- "$temp_file"' EXIT

cat > "$temp_file" <<'EOF'
[Desktop Entry]
Type=Application
Name=OpenRoom Kiosk
Comment=Start the OpenRoom controller after graphical login
Exec=/usr/bin/openroom --kiosk
Terminal=false
X-GNOME-Autostart-enabled=true
EOF

install -m 0644 -o "$TARGET_USER" -g "$TARGET_GROUP" "$temp_file" "$AUTOSTART_FILE"

echo "Enabled OpenRoom kiosk autostart for $TARGET_USER at $AUTOSTART_FILE"
echo "Log out and back in, or reboot, to test the graphical-session launch."
