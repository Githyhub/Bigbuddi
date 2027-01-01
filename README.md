<p align="center">
  <img src="images/logo.png" alt="Bigbuddi penguin mascot" width="230">
</p>

# Bigbuddi

Bigbuddi is a native C++20 / Qt 6 single-display meeting appliance with a keypad,
participant gallery, meeting controls, and live backend console. This beta uses the public Zoom
Meeting SDK on ARM64 Ubuntu. The optional ZRC backend controls an existing
Zoom Room instead.

> This is a Meeting SDK application, not the official Zoom Rooms media client.
> The optional ZRC mode requires a separate, already activated Zoom Room.

> [!WARNING]
> Bigbuddi is a proof of concept. Configure a Zoom Meeting SDK app and its
> credentials for your deployment.
>
> - **Meeting access** depends on the Zoom account and meeting settings.
>   Meetings outside the SDK app’s account may require an authenticated attendee
>   or an approved anonymous-join exception.
>   [Zoom Meeting SDK authorization](https://developers.zoom.us/docs/meeting-sdk/auth/)
> - **The native gallery** needs Zoom’s local recording permission to receive
>   participant video. The host can grant Bigbuddi that permission directly.
> - **Whiteboard** has been removed from the native app.

## Screenshots

| Bigbuddi lobby | Native meeting gallery with test participants |
| --- | --- |
| ![Bigbuddi lobby with Meet now, Join, and Settings](docs/screenshots/lobby.png) | ![Native participant gallery and meeting toolbar](docs/screenshots/native-gallery.png) |

<details>
<summary>Zoom Marketplace app setup</summary>

![Zoom Marketplace development app with the public client OAuth setting highlighted](screeny.png)

</details>

## Branches

- `main` is the native Jetson app. Participant video uses the Linux Meeting SDK.
- `experiment/rtms-preview` enables the experimental C++ RTMS active-speaker preview.
- `experiment/web-meeting-gallery` uses the Web Meeting SDK gallery in Qt WebEngine.

The experiments are separate from the deployed Jetson build. Zoom's meeting
admission and SDK app authorization rules apply to each one.
The earlier branch tips are available under the `archive/` tags.

## Jetson development

See [UI modernization](docs/UI_MODERNIZATION.md) for scope, build/tests and
[Backend console](docs/BACKEND_CONSOLE.md) for log-window controls.
See [Camera and microphone checks](docs/DEVICE_CHECKS.md) for local tests and
the consent-gated support installation popup.
Proprietary SDK packages, build outputs, and credentials are excluded from Git.

## Features

An optional [RTMS native-video experiment](docs/RTMS.md) receives and decodes
active-speaker video without the Meeting SDK raw-recording API. The downloaded
RTMS Linux SDK currently supports x64; direct Jetson use requires a Linux ARM64
RTMS library from Zoom.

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
- Firefox or a configured system browser for OAuth sign-in. Qt 6 WebEngine is required when building the optional legacy OAuth helper.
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
Startup opens the Zoom Rooms style lobby. **Join** opens the keypad and **Sign in**
opens account setup. The floating **settings gear** opens a light dialog with sidebar
navigation for devices, display preferences, statistics, network information, and help.
In a meeting, the floating toolbar opens **View**, **React**, and **More** popovers;
**More** includes chat, participants, settings, and host tools. **Leave** opens the
existing confirmation. Leaving a meeting returns to the lobby. **Ctrl+,** opens
settings; **Ctrl+Shift+,** opens advanced room controls; **Ctrl+Shift+L** opens logs.
In Settings, **Open Cheese** tests the webcam and **Open Volume Control**
selects the microphone. **Audio setup** opens Volume Control during a meeting.
See [Camera and microphone checks](docs/DEVICE_CHECKS.md) for installation and
input-device selection. The Qt camera preview is now optional.
The legacy `--split` option is accepted but now opens the same single main window.
Backend logs open on request with **Backend logs** or **Ctrl+Shift+L**.

To use a non-default Zoom web domain, set `OPENROOM_ZOOM_WEB_DOMAIN` before launch. Do not set it for ordinary commercial Zoom accounts.

## Meeting SDK credentials

The native endpoint is built against Zoom Meeting SDK for Linux `7.2.1.5860`. Do not downgrade ARM64 targets to `7.1.5.4434`: that release has a confirmed Zoom SDK defect where `SDKAuth()` can return success without ever delivering the authentication callback.

When built with `-DOPENROOM_BACKEND=MEETING`, **Zoom SDK authentication** accepts a Zoom Meeting SDK Client ID and Client Secret. QtKeychain stores the Client Secret in Ubuntu's Secret Service. The Client ID is non-secret and is stored in application settings.

In **Join meeting**, enter the meeting number and optional passcode in their separate fields. Bigbuddi generates a one-hour HS256 JWT bound only to the meeting ID, authenticates the native Meeting SDK, and automatically continues the pending join after Zoom returns success. Generated JWTs are held only in memory, are never persisted or logged, and their temporary byte buffer is cleared after Zoom returns the authentication result. `OPENROOM_MEETING_SDK_JWT` remains available as an advanced one-time override.

Bigbuddi renders remote participant cameras through the native Linux Meeting SDK raw-data interface. Zoom requires the appliance to be the host or co-host, receive local-recording permission from the host, or join with a valid app privilege token before raw frames are delivered. Bigbuddi retries when that privilege changes and uses the received frames only for the on-screen gallery; it does not write a recording file.

### Public OAuth local-recording token

The native app can obtain the app privilege token from a public Zoom General OAuth app. Enable **Use Public Client OAuth**, add `meeting:read:local_recording_token` for user-level access or `meeting:read:local_recording_token:admin` for account-level access, and register `http://127.0.0.1/callback` in the OAuth allow list. The authorizing Zoom user must be the meeting host or an account admin with access to that meeting, and local recording must be enabled for the meeting.

The build includes Public Client ID `3U2ZO5XnSaOA13AJ4lVm1g`. In **Zoom SDK authentication**, choose **Authorize with Zoom**. A previously saved Public Client ID takes precedence. Bigbuddi generates an S256 PKCE verifier and anti-forgery state, starts a loopback listener on an ephemeral `127.0.0.1` port, and opens Zoom's consent page in Firefox or the system default browser. The bundled Firefox is preferred when available. No client secret or Basic Authorization header is used. The rotating refresh token is stored in Ubuntu Keyring; the PKCE verifier, access token, and meeting-specific local-recording token remain in memory only. The Public Client ID is also used as the Meeting SDK `publicAppKey`, so a Meeting SDK JWT is not required when this public-client path is configured. See [OAuth browser behavior](docs/EMBEDDED_OAUTH.md) for details.

Immediately before a join, Bigbuddi refreshes OAuth if needed, requests `GET /v2/meetings/{meetingId}/jointoken/local_recording`, and passes the returned value through `withoutloginuserJoin.app_privilege_token`. If OAuth has not been authorized or Zoom rejects the request, Bigbuddi still joins normally and waits for the host to grant local-recording permission.

Bigbuddi writes credential-safe runtime diagnostics to `~/.local/state/openroom/openroom.log` in addition to the launching terminal. Authentication logs include JWT claim presence and timing, the synchronous SDK return, the asynchronous Zoom callback, and readable result names; token contents, Client IDs, meeting numbers, passcodes, and secrets are never logged. Follow the log live with:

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
3. Enter the 16-character code in Bigbuddi's **ZRC Pairing** view.
4. Wait for the verified connected state.

Activation codes expire after 10 days and are required only for the initial controller sign-in. Bigbuddi masks the code in logs and does not persist it.

See [zoom_room_linux_plan.md](zoom_room_linux_plan.md) for architecture, SDK lifecycle, delivery phases, and ARM64 acceptance criteria.

## Project attribution and references

Developed through the Zoom Fellows initiative at Arizona State University
(Next Lab). References used in the project:

- [Linux Meeting SDK sample](https://github.com/tanchunsiong/zoom_meetingsdk_linux_rawdatademos)
- [Zoom developer skills](https://github.com/zoom/skills)
- [Zoom RTMS cross-platform wrapper](https://github.com/zoom/rtms)
- [Jetson Nano Ubuntu 20.04 image](https://github.com/Qengineering/Jetson-Nano-Ubuntu-20-image)
