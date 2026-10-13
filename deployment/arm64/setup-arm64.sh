#!/usr/bin/env bash

set -euo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BUILD_DIR="$PROJECT_ROOT/build-arm64"
SDK_LIBRARY="$PROJECT_ROOT/third_party/zoom-meeting-sdk/libmeetingsdk.so"

case "$(uname -m)" in
    aarch64|arm64) ;;
    *)
        echo "This bundle contains an ARM64 Zoom Meeting SDK and must be built on ARM64 Linux." >&2
        echo "Detected architecture: $(uname -m)" >&2
        exit 1
        ;;
esac

for command_name in cmake ninja c++; do
    if ! command -v "$command_name" >/dev/null 2>&1; then
        echo "Missing required command: $command_name" >&2
        echo "Install the packages listed in deployment/arm64/DEPLOY.md, then rerun this script." >&2
        exit 1
    fi
done

if [[ ! -f "$SDK_LIBRARY" ]]; then
    echo "Missing Zoom Meeting SDK library: $SDK_LIBRARY" >&2
    exit 1
fi

if ! file "$SDK_LIBRARY" | grep -q "ARM aarch64"; then
    echo "The staged Zoom Meeting SDK library is not an AArch64 binary." >&2
    exit 1
fi

cmake -S "$PROJECT_ROOT" -B "$BUILD_DIR" -G Ninja \
    -DOPENROOM_BACKEND=MEETING \
    -DCMAKE_BUILD_TYPE=Release
cmake --build "$BUILD_DIR"

echo
echo "OpenRoom ARM64 build completed:"
echo "  $BUILD_DIR/openroom_native"
echo
echo "Before launching, obtain a short-lived Meeting SDK JWT from your secure token service:"
echo "  export OPENROOM_MEETING_SDK_JWT='your-short-lived-token'"
echo "  export OPENROOM_DISPLAY_NAME='Conference Room'"
echo "  deployment/arm64/launch-openroom.sh --split"
