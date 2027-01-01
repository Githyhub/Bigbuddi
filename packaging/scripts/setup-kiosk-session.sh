#!/usr/bin/env bash

set -euo pipefail

TARGET_USER="${SUDO_USER:-$(id -un)}"
TARGET_GROUP="$(id -gn "$TARGET_USER")"
USER_HOME="$(getent passwd "$TARGET_USER" | cut -d: -f6)"

if [[ -z "$USER_HOME" || ! -d "$USER_HOME" ]]; then
    echo "Unable to resolve the home directory for $TARGET_USER" >&2
    exit 1
fi

if [[ -x /usr/bin/bigbuddi ]]; then
    LAUNCHER=/usr/bin/bigbuddi
elif [[ -x /usr/bin/openroom ]]; then
    LAUNCHER=/usr/bin/openroom
else
    echo "Install the Bigbuddi package before enabling kiosk autostart." >&2
    exit 1
fi

AUTOSTART_DIR="$USER_HOME/.config/autostart"
AUTOSTART_FILE="$AUTOSTART_DIR/openroom.desktop"

install -d -m 0755 -o "$TARGET_USER" -g "$TARGET_GROUP" "$AUTOSTART_DIR"

temp_file="$(mktemp)"
trap 'rm -f -- "$temp_file"' EXIT

cat > "$temp_file" <<EOF
[Desktop Entry]
Type=Application
Name=Bigbuddi Kiosk
Comment=Start the Bigbuddi controller after graphical login
Exec=$LAUNCHER --kiosk
Terminal=false
X-GNOME-Autostart-enabled=true
EOF

install -m 0644 -o "$TARGET_USER" -g "$TARGET_GROUP" "$temp_file" "$AUTOSTART_FILE"

echo "Enabled Bigbuddi kiosk autostart for $TARGET_USER at $AUTOSTART_FILE"
echo "Log out and back in, or reboot, to test the graphical-session launch."
