#!/usr/bin/env bash

set -euo pipefail

VERSION="${OPENROOM_VERSION:-1.0.0}"
ARCH="${1:-$(dpkg --print-architecture)}"
REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BINARY="$REPO_ROOT/build/openroom_native"
BACKEND_FILE="$REPO_ROOT/build/openroom-backend.txt"
PACKAGE_NAME="openroom_${VERSION}_${ARCH}"
OUTPUT="$REPO_ROOT/${PACKAGE_NAME}.deb"
BUILD_ROOT="$(mktemp -d "/tmp/${PACKAGE_NAME}.XXXXXX")"

cleanup() {
    rm -rf -- "$BUILD_ROOT"
}
trap cleanup EXIT

case "$ARCH" in
    amd64|arm64) ;;
    *)
        echo "Unsupported Debian architecture: $ARCH (expected amd64 or arm64)" >&2
        exit 2
        ;;
esac

if [[ ! -x "$BINARY" ]]; then
    echo "Missing executable: $BINARY" >&2
    echo "Build first with: cmake -B build -S . -G Ninja && cmake --build build" >&2
    exit 1
fi

BINARY_DESCRIPTION="$(file -b "$BINARY")"
if [[ "$ARCH" == "amd64" && "$BINARY_DESCRIPTION" != *"x86-64"* ]]; then
    echo "The requested amd64 package does not match the compiled binary: $BINARY_DESCRIPTION" >&2
    exit 1
fi
if [[ "$ARCH" == "arm64" && "$BINARY_DESCRIPTION" != *"ARM aarch64"* ]]; then
    echo "The requested arm64 package does not match the compiled binary: $BINARY_DESCRIPTION" >&2
    exit 1
fi

BACKEND="${OPENROOM_BACKEND:-}"
if [[ -z "$BACKEND" && -f "$BACKEND_FILE" ]]; then
    BACKEND="$(tr -d '[:space:]' < "$BACKEND_FILE")"
fi
BACKEND="${BACKEND:-ZRC}"

if [[ "$BACKEND" == "MEETING" && "$ARCH" != "arm64" ]]; then
    echo "The staged Meeting SDK is ARM64-only; refusing to package its non-functional host fallback as $ARCH" >&2
    exit 1
fi

if [[ "$ARCH" == "arm64" && "$BACKEND" == "ZRC" && ! -f "$REPO_ROOT/zrcsdk/libs/libZRCSdk.so" ]]; then
    echo "Missing ARM64 ZRC SDK library: zrcsdk/libs/libZRCSdk.so" >&2
    exit 1
fi
if [[ "$ARCH" == "arm64" && "$BACKEND" == "MEETING" && ! -f "$REPO_ROOT/third_party/zoom-meeting-sdk/libmeetingsdk.so" ]]; then
    echo "Missing ARM64 Meeting SDK library: third_party/zoom-meeting-sdk/libmeetingsdk.so" >&2
    exit 1
fi

echo "Building Debian package: ${PACKAGE_NAME}.deb (backend: $BACKEND)"

install -d \
    "$BUILD_ROOT/DEBIAN" \
    "$BUILD_ROOT/opt/openroom/bin" \
    "$BUILD_ROOT/opt/openroom/lib" \
    "$BUILD_ROOT/usr/bin" \
    "$BUILD_ROOT/usr/lib/systemd/user" \
    "$BUILD_ROOT/usr/share/applications" \
    "$BUILD_ROOT/usr/share/doc/openroom" \
    "$BUILD_ROOT/usr/share/icons/hicolor/256x256/apps"

install -m 0755 "$BINARY" "$BUILD_ROOT/opt/openroom/bin/openroom_native"
install -m 0644 "$REPO_ROOT/README.md" "$BUILD_ROOT/usr/share/doc/openroom/README.md"
install -m 0644 "$REPO_ROOT/packaging/systemd/openroom.service" \
    "$BUILD_ROOT/usr/lib/systemd/user/openroom.service"

if [[ -f "$REPO_ROOT/ZoomBuddi.png" ]]; then
    install -m 0644 "$REPO_ROOT/ZoomBuddi.png" \
        "$BUILD_ROOT/usr/share/icons/hicolor/256x256/apps/openroom.png"
fi

if [[ "$ARCH" == "arm64" && "$BACKEND" == "ZRC" ]]; then
    install -m 0644 "$REPO_ROOT/zrcsdk/libs/libZRCSdk.so" \
        "$BUILD_ROOT/opt/openroom/lib/libZRCSdk.so"
fi

if [[ "$ARCH" == "arm64" && "$BACKEND" == "MEETING" ]]; then
    MEETING_DEST="$BUILD_ROOT/opt/openroom/lib/meetingsdk"
    install -d "$MEETING_DEST"
    install -m 0644 "$REPO_ROOT/third_party/zoom-meeting-sdk/libmeetingsdk.so" \
        "$MEETING_DEST/libmeetingsdk.so"
    for runtime_dir in images imjs json libglib2 qt_libs; do
        if [[ -d "$REPO_ROOT/third_party/zoom-meeting-sdk/$runtime_dir" ]]; then
            cp -a "$REPO_ROOT/third_party/zoom-meeting-sdk/$runtime_dir" "$MEETING_DEST/"
        fi
    done
fi

cat > "$BUILD_ROOT/DEBIAN/control" <<EOF
Package: openroom
Version: ${VERSION}
Section: net
Priority: optional
Architecture: ${ARCH}
Maintainer: OpenRoom Project <support@zoomlab.local>
Depends: libqt6core6, libqt6gui6, libqt6network6, libqt6qml6, libqt6quick6, libqt6quickcontrols2-6, qml6-module-qtquick, qml6-module-qtquick-controls, qml6-module-qtquick-layouts, qml6-module-qtquick-templates, qml6-module-qtqml-workerscript
Description: Native Linux Zoom meeting appliance
 OpenRoom provides a dual-display Qt/QML meeting endpoint or Zoom Rooms
 controller, plus a ZR-CSAPI TCP control endpoint.
EOF

cat > "$BUILD_ROOT/DEBIAN/postinst" <<'EOF'
#!/bin/sh
set -e
systemctl daemon-reload >/dev/null 2>&1 || true
exit 0
EOF
chmod 0755 "$BUILD_ROOT/DEBIAN/postinst"

cat > "$BUILD_ROOT/usr/bin/openroom" <<'EOF'
#!/usr/bin/env bash
set -e
export LD_LIBRARY_PATH="/opt/openroom/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
if [[ -d /opt/openroom/lib/meetingsdk ]]; then
    export LD_LIBRARY_PATH="/opt/openroom/lib/meetingsdk:/opt/openroom/lib/meetingsdk/qt_libs:/opt/openroom/lib/meetingsdk/libglib2/lib:$LD_LIBRARY_PATH"
    cd /opt/openroom/lib/meetingsdk
fi
exec /opt/openroom/bin/openroom_native "$@"
EOF
chmod 0755 "$BUILD_ROOT/usr/bin/openroom"

cat > "$BUILD_ROOT/usr/share/applications/openroom.desktop" <<'EOF'
[Desktop Entry]
Name=OpenRoom
Comment=Zoom meeting endpoint or Zoom Rooms controller
Exec=/usr/bin/openroom
Terminal=false
Type=Application
Icon=openroom
Categories=Network;AudioVideo;VideoConference;
EOF

dpkg-deb --build --root-owner-group "$BUILD_ROOT" "$OUTPUT"
echo "Created $OUTPUT"
