#!/usr/bin/env bash

set -euo pipefail

VERSION="${OPENROOM_VERSION:-1.0.0}"
ARCH="${1:-$(dpkg --print-architecture)}"
REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BINARY="$REPO_ROOT/build/openroom_native"
BACKEND_FILE="$REPO_ROOT/build/openroom-backend.txt"
OAUTH_BROWSER="$REPO_ROOT/build/openroom_oauth_browser"
OAUTH_BUILD_FILE="$REPO_ROOT/build/openroom-embedded-oauth.txt"
WEB_GALLERY_BUILD_FILE="$REPO_ROOT/build/openroom-web-gallery.txt"
WEB_GALLERY="$REPO_ROOT/build/openroom_web_gallery"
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
    "$BUILD_ROOT/usr/share/pixmaps"

install -m 0755 "$BINARY" "$BUILD_ROOT/opt/openroom/bin/openroom_native"
OAUTH_DEPENDENCIES=""
if [[ -f "$OAUTH_BUILD_FILE" && "$(tr -d '[:space:]' < "$OAUTH_BUILD_FILE")" == "ON" ]]; then
    if [[ ! -x "$OAUTH_BROWSER" ]]; then
        echo "Embedded OAuth was enabled, but openroom_oauth_browser is missing. Build the complete app first." >&2
        exit 1
    fi
    install -m 0755 "$OAUTH_BROWSER" "$BUILD_ROOT/opt/openroom/bin/openroom_oauth_browser"
    # Minimal Ubuntu installations omit the engine subprocess when only the
    # widgets package is installed with --no-install-recommends.
    OAUTH_DEPENDENCIES=", libqt6webenginewidgets6, libqt6webenginecore6-bin, libqt6webengine6-data"
fi
if [[ -f "$WEB_GALLERY_BUILD_FILE" && "$(tr -d '[:space:]' < "$WEB_GALLERY_BUILD_FILE")" == "ON" ]]; then
    if [[ ! -x "$WEB_GALLERY" ]]; then
        echo "The Web Meeting SDK gallery is enabled. Build openroom_web_gallery first." >&2
        exit 1
    fi
    install -m 0755 "$WEB_GALLERY" "$BUILD_ROOT/opt/openroom/bin/openroom_web_gallery"
    OAUTH_DEPENDENCIES=", libqt6webenginewidgets6, libqt6webenginecore6-bin, libqt6webengine6-data"
fi
install -m 0644 "$REPO_ROOT/README.md" "$BUILD_ROOT/usr/share/doc/openroom/README.md"
install -m 0644 "$REPO_ROOT/packaging/systemd/openroom.service" \
    "$BUILD_ROOT/usr/lib/systemd/user/openroom.service"

install -m 0644 "$REPO_ROOT/images/zoombuddi_penguin_logo.png" \
    "$BUILD_ROOT/usr/share/pixmaps/bigbuddi.png"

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
Maintainer: Bigbuddi Project <support@zoomlab.local>
Depends: libqt6core6, libqt6gui6, libqt6network6, libqt6qml6, libqt6quick6, libqt6quickcontrols2-6, qml6-module-qtquick, qml6-module-qtquick-controls, qml6-module-qtquick-layouts, qml6-module-qtquick-templates, qml6-module-qtqml-workerscript${OAUTH_DEPENDENCIES}
Description: Bigbuddi native Linux Zoom meeting appliance
 Bigbuddi provides a Qt/QML meeting endpoint or Zoom Rooms
 controller, plus a ZR-CSAPI TCP control endpoint.
EOF

cat > "$BUILD_ROOT/DEBIAN/postinst" <<'EOF'
#!/bin/sh
set -e
systemctl daemon-reload >/dev/null 2>&1 || true
exit 0
EOF
chmod 0755 "$BUILD_ROOT/DEBIAN/postinst"

cat > "$BUILD_ROOT/usr/bin/bigbuddi" <<'EOF'
#!/usr/bin/env bash
set -e
export LD_LIBRARY_PATH="/opt/openroom/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
if [[ -d /opt/openroom/lib/meetingsdk ]]; then
    export LD_LIBRARY_PATH="/opt/openroom/lib/meetingsdk:/opt/openroom/lib/meetingsdk/qt_libs:/opt/openroom/lib/meetingsdk/libglib2/lib:$LD_LIBRARY_PATH"
    cd /opt/openroom/lib/meetingsdk
fi
exec /opt/openroom/bin/openroom_native "$@"
EOF
chmod 0755 "$BUILD_ROOT/usr/bin/bigbuddi"
ln -s bigbuddi "$BUILD_ROOT/usr/bin/openroom"

cat > "$BUILD_ROOT/usr/share/applications/bigbuddi.desktop" <<'EOF'
[Desktop Entry]
Name=Bigbuddi
Comment=Zoom meeting endpoint or Zoom Rooms controller
Exec=/usr/bin/bigbuddi
Terminal=false
Type=Application
Icon=bigbuddi
Categories=Network;AudioVideo;VideoConference;
EOF

dpkg-deb --build --root-owner-group "$BUILD_ROOT" "$OUTPUT"
echo "Created $OUTPUT"
