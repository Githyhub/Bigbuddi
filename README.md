<div align="center">

  <img src="images/logo.png" alt="ZoomBuddi Penguin Mascot" width="230" />

  # ZoomBuddi
  
  **A High-Performance Native Linux Zoom Room Appliance for Embedded ARM Single-Board Computers**

  [![Platform](https://img.shields.io/badge/Platform-ARM64%20%7C%20Linux%20%7C%20Ubuntu-orange.svg)](#hardware-support)
  [![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C.svg)](#architecture)
  [![Qt](https://img.shields.io/badge/Qt-6.x%20%2F%20QML-41CD52.svg)](#architecture)
  [![Zoom SDK](https://img.shields.io/badge/Zoom%20Meeting%20SDK-Linux%20ARM64-2D8CFF.svg)](#zoom-backends)
  [![ZR-CSAPI](https://img.shields.io/badge/Commercial%20AV-ZR--CSAPI%20Port%202244-purple.svg)](#crestron--commercial-av-automation-zr-csapi)
  [![License](https://img.shields.io/badge/License-MIT-green.svg)](#license)

  <p align="center">
    <strong>ZoomBuddi</strong> brings native Zoom Room conference room appliance capabilities to affordable, low-power ARM single-board computers including the <strong>NVIDIA Jetson Nano</strong> and <strong>Raspberry Pi</strong>. Built with modern C++20 and hardware-accelerated Qt 6 Quick / QML, it delivers a dual-display conference experience with commercial AV automation.
  </p>

</div>

---

## 📑 Table of Contents

- [Overview & Architecture](#-overview--architecture)
- [Dual-Display Appliance System](#-dual-display-appliance-system)
  - [1. TV Display (Screen 1)](#1-tv-display-screen-1---qmlmaintvqml)
  - [2. Desk Touch Controller (Screen 2)](#2-desk-touch-controller-screen-2---qmlmaincontrollerqml)
- [Key Features](#-key-features)
- [Zoom Backends](#-zoom-backends)
- [Commercial AV Automation (ZR-CSAPI)](#-commercial-av-automation-zr-csapi)
- [Hardware Pipeline & Compatibility](#-hardware-pipeline--compatibility)
- [Codebase Structure](#-codebase-structure)
- [Prerequisites & Build Instructions](#-prerequisites--build-instructions)
- [Deployment on ARM64 / NVIDIA Jetson](#-deployment-on-arm64--nvidia-jetson)
- [Project Attribution](#-project-attribution)

---

## 🌟 Overview & Architecture

Standard Zoom Rooms hardware packages cost thousands of dollars and depend on proprietary commercial hardware. **ZoomBuddi** bridges this gap by engineering an open, native Linux Zoom Room appliance running directly on accessible ARM64 single-board computers.

```
                    ┌────────────────────────────────────────────────────────┐
                    │                   ZoomBuddi Engine                     │
                    │               (C++20 / Qt 6 Quick / QML)              │
                    └───────────┬────────────────────────────────┬───────────┘
                                │                                │
                   ┌────────────┴────────────┐      ┌────────────┴────────────┐
                   ▼                         ▼      ▼                         ▼
            ┌─────────────┐           ┌─────────────┐┌─────────────┐   ┌─────────────┐
            │  Screen 1:  │           │  Screen 2:  ││  Meeting    │   │  Commercial │
            │  TV Display │           │ Desk Touch  ││  SDK / ZRC  │   │  AV Control │
            │ (Video Wall)│           │ (Neat Pad)  ││   Backend   │   │  (ZR-CSAPI) │
            └─────────────┘           └─────────────┘└─────────────┘   └─────────────┘
                   │                         │              │                 │
                   ▼                         ▼              ▼                 ▼
             HDMI-0 / TV               Touch Display   Zoom Cloud        TCP 2244 (Crestron)
```

- **Dual-Display Decoupling:** Separates conference room video rendering from user controls.
- **Hardware-Accelerated QML:** Smooth 60 FPS user interface rendered using Qt Quick's Scene Graph.
- **Direct Zoom Meeting SDK Integration:** Connects directly into Zoom infrastructure with raw video frame streaming (`QQuickImageProvider`) and audio sinks.
- **Zero Heavy Electron Bloat:** Lightweight native binary requiring minimal RAM and CPU overhead.

---

## 🖥️ Dual-Display Appliance System

ZoomBuddi replicates enterprise conference room hardware (such as Neat Pad, Poly Studio, and Cisco Room kits) using a dual-display topology:

### 1. TV Display (Screen 1 - `qml/MainTV.qml`)
- **Idle State:** Displays high-resolution ambient wallpaper, room name (e.g. `ZoomRoom2`), live digital clock and date, 6-letter ad-hoc pairing key (`RPUEOO`), and meeting status cards.
- **In-Meeting State:** Full-screen video conference wall featuring a dynamic participant gallery grid displaying up to 9 concurrent 360p video streams driven by Zoom raw data frames (`image://meetingvideo/<userId>`), active speaker highlights, and reaction emoji overlays.
- **Diagnostics Access:** Press `F12` or click the status icon to toggle the on-screen diagnostics overlay.

### 2. Desk Touch Controller (Screen 2 - `qml/MainController.qml`)
- Modeled after dedicated tabletop controllers (Neat Pad, Poly TC8).
- **Direct Dial Keypad:** Dedicated dial pad to enter Meeting ID and Passcodes with touch and physical keyboard support.
- **In-Meeting Controller (`MeetingControls.qml`):** Crisp controls for Mute Mic, Camera Stop/Start, Screen Sharing, Participants management, Security Lock, and End Meeting.
- **Pairing & Credentials (`PairingView.qml`):** Enter ZRC pairing codes or paste Zoom Meeting SDK JWT credentials.
- **Audio & Video Settings (`SettingsView.qml`):** Real-time microphone VU meter, test audio speaker tone generator, and PTZ camera presets.
- **Diagnostics Console (`DebugTerminal.qml`):** Full live diagnostics console with real-time log output, error toasts, and event filtering.

---

## 🚀 Key Features

- **Direct Dial Keypad & Input Handling:**
  - Numbers-only input enforcement rejecting non-numeric characters.
  - Automatic Meeting ID formatting as digits are typed (`123 4567 8901`).
  - Active field switching with vivid Zoom Blue indicators.
  - Passcode visibility toggle (`👁`) for quick room verification.
- **Live Backend Diagnostics Terminal:**
  - Real-time Qt/SDK log streaming (`qDebug`, `qInfo`, `qWarning`, `qCritical`).
  - Automatic error toast notifications when backend anomalies occur.
  - Filter chips for Errors (🔴), Warnings (🟠), and Info (🔵) with keyword search.
  - Built-in `⚡ Simulate Error` and `🔊 Audio Check` test tools.
- **Raw Media Streaming:**
  - `MeetingVideoProvider` streams raw YUV/RGB frames directly into QML UI elements without intermediate disk writes or IPC lag.
  - V4L2 camera autodetection and ALSA audio device binding.

---

## 🛡️ Zoom Backends

ZoomBuddi supports dual backends selectable at build or runtime:

1. **Zoom Meeting SDK (`-DOPENROOM_BACKEND=MEETING`)**
   - Native C++ Linux ARM64 Zoom Meeting SDK endpoint.
   - Authenticate via command-line `--jwt <token>`, environment variable `OPENROOM_MEETING_SDK_JWT`, or directly through the touch controller settings.
   - Full support for raw audio and video frame handling.

2. **Zoom Rooms Controller SDK (`-DOPENROOM_BACKEND=ZRC`)**
   - Connects to an existing Zoom Room host using standard activation codes or IP pairing.

---

## 🔌 Crestron & Commercial AV Automation (ZR-CSAPI)

ZoomBuddi implements a native TCP server listening on port **2244** providing full compatibility with Zoom's **Command Line / Control System API (ZR-CSAPI)**:

- **Compatible Systems:** Crestron, Extron, AMX, Q-SYS, Bitfocus Companion.
- **Broadcast Status:**
  ```text
  *s Call Status: InMeeting
  *s Audio Mute: on
  *s Video Mute: off
  ```
- **Supported Control Commands:**
  ```text
  zCommand Dial Start: 12345678901 mypasscode
  zCommand Audio Mute: on
  zCommand Call Disconnect
  ```
- **Test with Netcat:**
  ```bash
  nc 127.0.0.1 2244
  zStatus Call
  ```

---

## 🔌 Hardware Pipeline & Compatibility

| Component | Target Device | Pipeline / Interface |
|-----------|---------------|----------------------|
| **Core SBC** | NVIDIA Jetson Nano / Raspberry Pi 4/5 | Linux ARM64 (Ubuntu 20.04 / 22.04 / Debian) |
| **TV Display** | Conference Room Screen / Projector | HDMI-0 (`1920x1080 @ 60Hz`) |
| **Controller** | 7"-10" Capacitive Touchscreen | HDMI-1 / DSI / USB Touch (`1280x800`) |
| **Camera** | UVC USB Webcams / PTZ Conference Cams | Linux V4L2 (`/dev/video0`) |
| **Audio** | USB Speakerphone / Conference Puck | ALSA / PulseAudio / PipeWire |
| **Control** | Crestron / Extron Touchpanel | Ethernet TCP Port 2244 |

---

## 🗺️ Codebase Structure

```
ZoomBuddi/
├── CMakeLists.txt                 # Root CMake configuration (Qt6, Meeting SDK, ZRC SDK)
├── README.md                      # Project documentation and architectural guide
├── run.sh                         # Linux build and launch script
│
├── images/                        # Mascot, logo, and visual assets
│   ├── logo.png                   # Primary ZoomBuddi penguin mascot logo
│   └── zoombuddi_penguin_*.png    # Transparent and outlined mascot variants
│
├── src/                           # Core C++20 Backend & Engine
│   ├── main.cpp                   # Application entry point: screen layout, CLI flags
│   ├── RoomEngine.h / .cpp        # Primary controller bridging C++ SDK events to QML
│   ├── MeetingSDKAdapter.h / .cpp # Native Zoom Meeting SDK endpoint adapter
│   ├── ZRCSDKAdapter.h / .cpp     # Zoom Rooms Controller (ZRC) SDK adapter
│   ├── CSAPIServer.h / .cpp       # Crestron/Extron ZR-CSAPI server on port 2244
│   └── MeetingVideoProvider.h/.cpp# QQuickImageProvider streaming raw video to QML
│
├── qml/                           # Hardware-Accelerated Qt Quick / QML User Interface
│   ├── MainTV.qml                 # Screen 1: Room TV display (video wall, gallery grid)
│   ├── MainController.qml         # Screen 2: Tabletop touch controller
│   ├── background.jpg             # Ambient idle wallpaper
│   ├── qml.qrc                    # Qt resource bundle
│   └── components/                # Modular UI components
│       ├── BrandTheme.qml         # Zoom theme tokens (colors, typography, spacing)
│       ├── DialPad.qml            # Conference dial pad with numeric input formatting
│       ├── DebugTerminal.qml      # Live diagnostics console with error toasts
│       ├── MeetingControls.qml    # In-meeting controls (mute, camera, share, leave)
│       ├── PairingView.qml        # ZRC pairing code & Meeting SDK JWT entry
│       ├── SettingsView.qml       # Audio VU meters, speaker test tone, PTZ presets
│       └── ReactionOverlay.qml    # Floating reaction emojis
│
├── deployment/                    # Target deployment and provisioning tools
│   └── arm64/                     # NVIDIA Jetson & ARM64 target deployment tools
│       ├── DEPLOY.md              # Target system setup guide
│       ├── SERIAL-CONSOLE.md      # Serial UART console configuration
│       ├── setup-arm64.sh         # Dependency installer for Ubuntu ARM64
│       └── launch-openroom.sh     # Auto-display detection and kiosk launcher
│
├── packaging/                     # Debian package specs and systemd unit files
├── tests/                         # Automated validation suites (e.g. test_csapi.py)
├── tools/                         # Utilities (JWT tester, serial export tools)
└── third_party/                   # Third-party dependencies & Zoom SDK headers
```

---

## 🛠️ Prerequisites & Build Instructions

### 1. Install System Dependencies (Ubuntu / Debian ARM64 or x86_64)

```bash
sudo apt update
sudo apt install -y \
  build-essential cmake ninja-build file pkgconf \
  qt6-base-dev qt6-declarative-dev \
  qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-layouts \
  qml6-module-qtquick-templates qml6-module-qtqml-workerscript \
  libgtkmm-3.0-dev libx11-xcb1 libxcb-xfixes0 libxcb-shape0 \
  libxcb-shm0 libxcb-randr0 libxcb-image0 libxcb-keysyms1 libxcb-xtest0 \
  qtkeychain-qt6-dev gnome-keyring libsecret-tools
```

### 2. Configure and Compile

```bash
# Configure with CMake and Ninja
cmake -B build -S . -G Ninja -DOPENROOM_BACKEND=MEETING

# Build native binary
cmake --build build
```

### 3. Launching

```bash
# Side-by-side mode (simulates TV and Touch Controller on a single monitor)
./build/openroom_native --split

# Dual-screen kiosk mode (production deployment across two physical displays)
./build/openroom_native --kiosk

# Authenticate with Zoom Meeting SDK JWT directly:
./build/openroom_native --kiosk --jwt "<YOUR_ZOOM_SDK_JWT>"
```

---

## 🚀 Deployment on ARM64 / NVIDIA Jetson

For embedded installations using serial UART:
- **Port:** `COM17` (or `/dev/ttyUSB0`)
- **Baud Rate:** `115200`
- **Helper Script:** Run `python tools/export_to_jetson.py` to automatically bundle updated source code, transmit it over the serial connection, and trigger a native recompile on the target.

---

## 📄 License

This project is licensed under the MIT License. See [LICENSE](LICENSE) for details.

---

## 🤝 Project Attribution

Developed as part of the **Zoom Fellows** initiative at **Arizona State University (Next Lab)**.
Special thanks to the open-source Linux media community and the Zoom Developer Platform teams.
