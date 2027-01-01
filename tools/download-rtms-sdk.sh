#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
case "$(uname -sm)" in
    'Linux x86_64') ;;
    *) echo 'Zoom currently publishes this SDK for Linux x64 only. Obtain a Linux ARM64 package from Zoom for Jetson.' >&2; exit 2 ;;
esac
SDK_DIR="$ROOT/third_party/zoom-rtms-sdk"
ARCHIVE="$(mktemp)"
trap 'rm -f -- "$ARCHIVE"' EXIT
curl --fail --location --proto '=https' --tlsv1.2 \
    'https://github.com/zoom/rtms-sdk-cpp/releases/download/linux-1.0.4/librtmsdk.0.20260319.tar.gz' \
    --output "$ARCHIVE"
echo "483fce8f154adb856d3853b97e4074d4a0b26cd9775a9e906f0aa1f2f4476b8d  $ARCHIVE" | sha256sum --check
mkdir -p "$SDK_DIR"
tar -xzf "$ARCHIVE" -C "$SDK_DIR"
echo "RTMS SDK linux-1.0.4 installed in $SDK_DIR"
