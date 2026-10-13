#!/usr/bin/env bash
set -euo pipefail

DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$DIR"

export DISPLAY="${DISPLAY:-:0}"
if [ -z "${WAYLAND_DISPLAY:-}" ] && [ -e "/mnt/wslg/runtime-dir/wayland-0" ]; then
    export WAYLAND_DISPLAY="wayland-0"
fi
if [ -z "${XDG_RUNTIME_DIR:-}" ] && [ -d "/mnt/wslg/runtime-dir" ]; then
    export XDG_RUNTIME_DIR="/mnt/wslg/runtime-dir"
fi

# Locate compiled binary
BINARY=""
if [ -x "$DIR/build-arm64/openroom_native" ]; then
    BINARY="$DIR/build-arm64/openroom_native"
elif [ -x "$DIR/build/openroom_native" ]; then
    BINARY="$DIR/build/openroom_native"
elif [ -x "$DIR/build-meeting-host/openroom_native" ]; then
    BINARY="$DIR/build-meeting-host/openroom_native"
else
    echo "Configuring and compiling native C++ Qt 6 OpenRoom..."
    cmake -B build -S . -G Ninja
    cmake --build build
    BINARY="$DIR/build/openroom_native"
fi

prepend_library_path() {
    local directory="$1"
    [ -d "$directory" ] || return 0
    LD_LIBRARY_PATH="$directory${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
}

has_dynamic_symbol() {
    local library="$1"
    local symbol="$2"

    if command -v readelf >/dev/null 2>&1; then
        readelf --wide --dyn-syms "$library" 2>/dev/null |
            awk -v symbol="$symbol" '$NF ~ ("^" symbol "(@@[^[:space:]]*)?$") { found = 1 } END { exit !found }'
    elif command -v nm >/dev/null 2>&1; then
        nm -D "$library" 2>/dev/null |
            awk -v symbol="$symbol" '$NF ~ ("^" symbol "(@@[^[:space:]]*)?$") { found = 1 } END { exit !found }'
    else
        return 1
    fi
}

configure_jetson_graphics() {
    local mode="${OPENROOM_GRAPHICS_MODE:-auto}"

    case "$mode" in
        auto|native) ;;
        software)
            export LIBGL_ALWAYS_SOFTWARE=1
            export QT_QUICK_BACKEND=software
            echo "OpenRoom graphics: forced software rendering." >&2
            return
            ;;
        *)
            echo "Invalid OPENROOM_GRAPHICS_MODE '$mode' (expected auto, native, or software)." >&2
            exit 2
            ;;
    esac

    [[ "$mode" == "native" ]] && return

    # Some Jetson R32 images redirect libdrm.so.2 to NVIDIA's legacy NVDC.
    # Mesa then cannot load because NVDC omits drmCloseBufferHandle.
    [[ -f /etc/nv_tegra_release ]] || return
    command -v dpkg-query >/dev/null 2>&1 || return

    local standard_libdrm=""
    local candidate
    while IFS= read -r candidate; do
        if [[ -f "$candidate" ]] && has_dynamic_symbol "$candidate" drmCloseBufferHandle; then
            standard_libdrm="$candidate"
            break
        fi
    done < <(dpkg-query -L libdrm2 2>/dev/null | grep -E '/libdrm\.so\.2\.[0-9.]+$' || true)

    [[ -n "$standard_libdrm" ]] || return

    local active_libdrm
    active_libdrm="$(readlink -f "$(dirname "$standard_libdrm")/libdrm.so.2" 2>/dev/null || true)"
    [[ -n "$active_libdrm" && -f "$active_libdrm" ]] || return
    has_dynamic_symbol "$active_libdrm" drmCloseBufferHandle && return

    local runtime_parent="${XDG_RUNTIME_DIR:-/tmp/openroom-runtime-$UID}"
    local compatibility_dir="$runtime_parent/openroom-compat-lib"
    if [[ ! -d "$runtime_parent" ]]; then
        install -d -m 0700 "$runtime_parent"
    fi
    install -d -m 0700 "$compatibility_dir"
    ln -sfn "$standard_libdrm" "$compatibility_dir/libdrm.so.2"
    prepend_library_path "$compatibility_dir"
    echo "OpenRoom graphics: isolated legacy Jetson libdrm override." >&2
}

ARCH="$(uname -m)"
SDK_ROOT="$DIR/third_party/zoom-meeting-sdk"

if [[ "$ARCH" == "aarch64" || "$ARCH" == "arm64" ]]; then
    # Native Jetson ARM64 environment with Zoom Meeting SDK
    if [ -d "$SDK_ROOT" ]; then
        prepend_library_path "$SDK_ROOT/libglib2/lib"
        prepend_library_path "$SDK_ROOT/qt_libs"
        prepend_library_path "$SDK_ROOT"
    fi
    configure_jetson_graphics
    export LD_LIBRARY_PATH
    export OPENROOM_DISPLAY_NAME="${OPENROOM_DISPLAY_NAME:-OpenRoom}"

    # Ensure Jetson system clock is not in the past (Jetson has no battery RTC)
    CURRENT_EPOCH=$(date +%s 2>/dev/null || echo 0)
    MIN_EPOCH=1791420000
    if [ "$CURRENT_EPOCH" -lt "$MIN_EPOCH" ]; then
        echo "Synchronizing Jetson system clock ($CURRENT_EPOCH < $MIN_EPOCH)..."
        echo jetson | sudo -S date -s "@$MIN_EPOCH" 2>/dev/null || true
    fi

    echo "=========================================================="
    echo " Starting OpenRoom Native Linux / ARM Appliance"
    echo " Arch:    $ARCH"
    echo " Binary:  $BINARY"
    echo " Display: $DISPLAY"
    echo " Usage:   ./run.sh [--kiosk] [--split] [--jwt <token>]"
    echo "=========================================================="

    if [ -d "$SDK_ROOT" ]; then
        cd "$SDK_ROOT"
    fi
    exec "$BINARY" "$@"
else
    # Host / WSLg x86_64 environment
    if grep -qi microsoft /proc/version 2>/dev/null; then
        export LIBGL_ALWAYS_SOFTWARE=1
        export QT_QUICK_BACKEND=software
    fi

    echo "=========================================================="
    echo " Starting OpenRoom Host Environment ($ARCH)"
    echo " Binary:  $BINARY"
    echo " Display: $DISPLAY"
    echo "=========================================================="

    exec "$BINARY" "$@"
fi
