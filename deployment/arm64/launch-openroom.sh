#!/usr/bin/env bash

set -euo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
SDK_ROOT="$PROJECT_ROOT/third_party/zoom-meeting-sdk"
BINARY=""
if [ -x "$PROJECT_ROOT/build-arm64/openroom_native" ]; then
    BINARY="$PROJECT_ROOT/build-arm64/openroom_native"
elif [ -x "$PROJECT_ROOT/build/openroom_native" ]; then
    BINARY="$PROJECT_ROOT/build/openroom_native"
fi

prepend_library_path() {
    local directory="$1"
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

configure_graphics() {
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

    # Some Jetson R32 images use a newer Ubuntu userspace while redirecting
    # libdrm.so.2 to NVIDIA's legacy NVDC implementation. Mesa then cannot load
    # because NVDC omits public libdrm symbols such as drmCloseBufferHandle.
    # Keep that system link untouched and override it only for this process.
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
    echo "OpenRoom graphics: isolated a legacy Jetson libdrm override; system libraries were not changed." >&2
}

if [[ "$(uname -m)" != "aarch64" && "$(uname -m)" != "arm64" ]]; then
    echo "The supplied Zoom Meeting SDK can only run on ARM64 Linux." >&2
    exit 1
fi

if [[ ! -x "$BINARY" ]]; then
    echo "Missing ARM64 build. Run deployment/arm64/setup-arm64.sh first." >&2
    exit 1
fi

if [[ -z "${OPENROOM_MEETING_SDK_JWT:-}" ]]; then
    echo "OPENROOM_MEETING_SDK_JWT is not set; OpenRoom will use Ubuntu Keyring credentials or request them in SDK Status." >&2
fi

prepend_library_path "$SDK_ROOT/libglib2/lib"
prepend_library_path "$SDK_ROOT/qt_libs"
prepend_library_path "$SDK_ROOT"
configure_graphics
export LD_LIBRARY_PATH
export OPENROOM_DISPLAY_NAME="${OPENROOM_DISPLAY_NAME:-OpenRoom}"

cd "$SDK_ROOT"
exec "$BINARY" "$@"
