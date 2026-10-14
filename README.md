# OpenRoom

OpenRoom is a native C++20 / Qt 6 single-display meeting appliance with a keypad,
participant gallery, meeting controls, and live backend console. This beta uses the public Zoom
Meeting SDK on ARM64 Ubuntu. The optional ZRC backend controls an existing
Zoom Room instead.

> This is a Meeting SDK application, not the official Zoom Rooms media client.
> The optional ZRC mode requires a separate, already activated Zoom Room.

## Jetson development branch

The single-display appliance, camera and microphone diagnostics, and native
participant-video receiver are developed on `jetson-video-rendering`.

See [UI modernization](docs/UI_MODERNIZATION.md) for scope, build/tests and
[Backend console](docs/BACKEND_CONSOLE.md) for log-window controls.
See [Camera and microphone checks](docs/DEVICE_CHECKS.md) for local tests and
the consent-gated support installation popup.
Proprietary SDK packages, build outputs, and credentials are excluded from Git.

## Features

The interface uses transparent panels over the bundled `Gradient Strides.jpg`
wallpaper (`qml/background.jpg`). Text stays white; navy brand colors tint the
panels and controls without hiding the image. Tokens and transparency values
live in `qml/components/BrandTheme.qml`.

- Native Qt Quick single-display interface: keypad and lobby share the main window.
- Participant video and a touch control bar appear on the same display during meetings.
- Native ARM64 Meeting SDK integration; activation-code pairing in optional ZRC mode.
- Meeting start, join, passcode, leave/end, audio, and video controls.
- Main-thread Linux SDK heartbeat at 150 ms.
- Multi-client ZR-CSAPI TCP server on port 2244.
- x86_64 emulation mode for desktop/WSL development.
- Simplified dark lobby without a calendar or local whiteboard.
- Backend log window with selectable/copyable output and a controller shortcut.

## Requirements

- Linux with Qt 6 Core, Gui, QML, Quick, Quick Controls 2, and Network development packages.
- CMake 3.16+, Ninja, and a C++20 compiler.
- For native ZRC operation: ARM64 Linux, glibc 2.27+, Zoom/network firewall access, and an activated Zoom Room.

## Build

```bash
cmake -B build -S . -G Ninja -DOPENROOM_BACKEND=MEETING
cmake --build build
```

Place the Linux ARM64 Meeting SDK in `third_party/zoom-meeting-sdk/` (not stored
in Git). Native Meeting SDK builds also require Qt6Keychain. On x86_64 the
Meeting backend uses host emulation; it does not load the ARM64 SDK library.

## Run

```bash
./run.sh
```

Useful options:

```bash
./build/openroom_native --kiosk
```

The application uses the primary display even when additional monitors are connected.
The keypad is visible immediately; wide displays also show the room lobby beside it.
Top and bottom bars are hidden. The floating **settings gear** opens meeting
controls, backend logs, audio setup, SDK status, and appliance settings.
**Meeting controls** opens the existing advanced controls; **Leave / end meeting**
opens the confirmation. Leaving a meeting returns to the keypad. **Ctrl+,** opens
the gear menu; **Ctrl+Shift+L** opens backend logs.
In Settings, **Open Cheese** tests the webcam and **Open Volume Control**
selects the microphone. **Audio setup** opens Volume Control during a meeting.
See [Camera and microphone checks](docs/DEVICE_CHECKS.md) for installation and
input-device selection. The Qt camera preview is now optional.
The legacy `--split` option is accepted but now opens the same single main window.
Backend logs open on request with **Backend logs** or **Ctrl+Shift+L**.

To use a non-default Zoom web domain, set `OPENROOM_ZOOM_WEB_DOMAIN` before launch. Do not set it for ordinary commercial Zoom accounts.

## Meeting SDK credentials

The native endpoint is built against Zoom Meeting SDK for Linux `7.2.1.5860`. Do not downgrade ARM64 targets to `7.1.5.4434`: that release has a confirmed Zoom SDK defect where `SDKAuth()` can return success without ever delivering the authentication callback.

When built with `-DOPENROOM_BACKEND=MEETING`, the **SDK Status** screen accepts a Zoom Meeting SDK Client ID and Client Secret. The Client Secret is stored by QtKeychain in Ubuntu's Secret Service rather than in OpenRoom settings. The Client ID is non-secret and is stored in application settings.

In **Join meeting**, enter the meeting number and optional passcode in their separate fields. OpenRoom generates a one-hour HS256 JWT bound only to the meeting ID, authenticates the native Meeting SDK, and automatically continues the pending join after Zoom returns success. Generated JWTs are held only in memory, are never persisted or logged, and their temporary byte buffer is cleared after Zoom returns the authentication result. `OPENROOM_MEETING_SDK_JWT` remains available as an advanced one-time override.

OpenRoom renders remote participant cameras through the native Linux Meeting SDK raw-data interface. Zoom requires the appliance to be the host or co-host, receive local-recording permission from the host, or join with a valid app privilege token before raw frames are delivered. OpenRoom retries when that privilege changes and uses the received frames only for the on-screen gallery; it does not write a recording file.

### Public OAuth local-recording token

The experimental `oauth-recording-token` branch can obtain the app privilege token from a public Zoom General OAuth app. Enable **Use Public Client OAuth**, add `meeting:read:local_recording_token` for user-level access or `meeting:read:local_recording_token:admin` for account-level access, and register `http://127.0.0.1/callback` in the OAuth allow list. The authorizing Zoom user must be the meeting host or an account admin with access to that meeting, and local recording must be enabled for the meeting.

In **SDK Status**, save the Public Client ID, then choose **Authorize this device with Zoom**. OpenRoom generates an S256 PKCE verifier and anti-forgery state, starts a loopback listener on an ephemeral `127.0.0.1` port, and opens Zoom's required consent page on the Jetson. No client secret or Basic Authorization header is used. The rotating refresh token is stored in Ubuntu Keyring; the PKCE verifier, access token, and meeting-specific local-recording token remain in memory only. The Public Client ID is also used as the Meeting SDK `publicAppKey`, so a Meeting SDK JWT is not required when this public-client path is configured.

Immediately before a join, OpenRoom refreshes OAuth if needed, requests `GET /v2/meetings/{meetingId}/jointoken/local_recording`, and passes the returned value through `withoutloginuserJoin.app_privilege_token`. If OAuth has not been authorized or Zoom rejects the request, OpenRoom still joins normally and waits for the host to grant local-recording permission.

OpenRoom writes credential-safe runtime diagnostics to `~/.local/state/openroom/openroom.log` in addition to the launching terminal. Authentication logs include JWT claim presence and timing, the synchronous SDK return, the asynchronous Zoom callback, and readable result names; token contents, Client IDs, meeting numbers, passcodes, and secrets are never logged. Follow the log live with:

```bash
tail -f ~/.local/state/openroom/openroom.log
```

## Test

```bash
QT_QPA_PLATFORM=offscreen python3 tests/test_csapi.py
```

## Pairing

1. Sign the target Zoom Room into its Zoom account.
2. In the Zoom admin portal, open **Room Management → Zoom Rooms** and retrieve or regenerate the room activation code.
3. Enter the 16-character code in OpenRoom's **ZRC Pairing** view.
4. Wait for the verified connected state.

Activation codes expire after 10 days and are required only for the initial controller sign-in. OpenRoom masks the code in logs and does not persist it.

See [zoom_room_linux_plan.md](zoom_room_linux_plan.md) for architecture, SDK lifecycle, delivery phases, and ARM64 acceptance criteria.
