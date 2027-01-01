# Bigbuddi ARM64 deployment bundle

This bundle builds Bigbuddi as a Qt/C++ Zoom Meeting SDK endpoint. It is a dedicated meeting participant, not an official or licensed Zoom Room.

## Target requirements

- Native ARM64/AArch64 Linux. Cross-architecture emulation is not supported for the supplied SDK.
- Ubuntu 20.04 or later.
- Zoom Meeting SDK for Linux `7.2.1.5860` or newer. ARM64 release `7.1.5.4434` has a known authentication-callback hang and must not be used.
- Qt 6 Core, Gui, Network, QML, Quick, and Quick Controls 2 development packages.
- Firefox or a system default browser for OAuth. Qt 6 WebEngine is required when building the optional legacy OAuth helper.
- CMake, Ninja, a C++20 compiler, GTK 3, and the XCB runtime dependencies required by Zoom.
- A short-lived Meeting SDK JWT obtained from a secure server.

Typical Ubuntu development packages:

```bash
sudo apt update
sudo apt install -y \
  build-essential cmake ninja-build file pkgconf \
  qt6-base-dev qt6-declarative-dev qt6-webengine-dev qt6-webengine-dev-tools libqt6webenginecore6-bin \
  qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-layouts \
  qml6-module-qtquick-templates qml6-module-qtqml-workerscript \
  libgtkmm-3.0-dev libx11-dev libx11-xcb1 libxcb-xfixes0 libxcb-shape0 \
  libxcb-shm0 libxcb-randr0 libxcb-image0 libxcb-keysyms1 libxcb-xtest0 \
  qtkeychain-qt6-dev gnome-keyring libsecret-tools
```

Package names can differ by Ubuntu release. Do not install or copy x86_64 libraries onto the ARM64 target.

## Build

From the bundle root:

```bash
chmod +x deployment/arm64/*.sh
deployment/arm64/setup-arm64.sh
```

## Launch

OAuth authorization opens the bundled Firefox when available, then
the system default browser (`xdg-open`) or another installed Firefox/Chromium.
The Public Client ID is preconfigured. OAuth launches an external browser.
See [OAuth browser behavior](../../docs/EMBEDDED_OAUTH.md).

```bash
export OPENROOM_MEETING_SDK_JWT="$(your-secure-token-client)"
export OPENROOM_DISPLAY_NAME="Conference Room"
deployment/arm64/launch-openroom.sh --split
```

Alternatively, open **Zoom SDK authentication**, save the Meeting SDK Client ID and Client Secret in Ubuntu Keyring, then use **Direct Dial**. Enter the meeting number and optional passcode in their separate fields. Bigbuddi will generate the short-lived meeting JWT and authenticate automatically for each application session.

Use `--kiosk` on the final dual-display appliance.

### Graphics selection

The ARM64 launcher defaults to `OPENROOM_GRAPHICS_MODE=auto`. Normal Ubuntu ARM boards retain their native GPU stack. On legacy Jetson R32 systems whose NVIDIA NVDC `libdrm` conflicts with a newer Ubuntu Mesa userspace, the launcher creates a private per-process compatibility link to Ubuntu's standard `libdrm`; it never replaces the system NVIDIA link.

For diagnostics, the selection can be overridden:

```bash
OPENROOM_GRAPHICS_MODE=native deployment/arm64/launch-openroom.sh --split
OPENROOM_GRAPHICS_MODE=software deployment/arm64/launch-openroom.sh --split
```

`native` disables compatibility detection. `software` is the final portable fallback and should normally be slower than `auto`.

## Transfer

The extracted SDK is large, so transfer this bundle over Ethernet, Wi-Fi, USB storage, or `scp`. A 115200-baud serial console is appropriate for setup commands and diagnostics, but not for transferring the Meeting SDK bundle.
