# UI modernization on the working beta

## Zoom Rooms reference layout

The October 30, 2026 UI pass uses the supplied [official Zoom Rooms photos](reference/zoom-rooms/2026-10-30/README.md) and [screen inventory](ZOOM_ROOMS_UI_REFERENCE.md). Startup now opens a wallpaper lobby with a split light and dark card, clock, account action, and meeting tiles. Join opens the existing keypad in a centered panel; leaving a meeting returns to the lobby.

The Settings button and Ctrl+, open a sidebar for General, Microphone, Speaker, Camera, Displays, Statistics, Network, Help, and About. The working device tests, speaker level, account setup, kiosk preference, logs, and advanced controls remain available. The Zoom SDK authentication screen provides separate cards for Zoom account authorization and Meeting SDK credentials. OAuth opens an external browser.

Meetings use a dark canvas, video-off placeholder, information popover, and a compact floating toolbar ordered Audio, Video, Share, View, React, More, and Leave. More exposes participants, chat, settings, and host tools. View filters the gallery and switches between gallery and speaker layouts. Reactions appear locally on this display. The bundled Noto Color Emoji font includes its license and requires no system installation.

The UI smoke test renders the lobby, join, account, and settings views at 1920×1080, 1280×720, 800×600, and 480×640; all nine settings categories; meeting popovers; participant video; and RTMS video. It checks navigation, microphone cleanup, view filtering, chat, host tools, sharing and leave confirmations, and the existing join contract without joining a real meeting.

```sh
cmake -S . -B build-ui-reference -G Ninja -DOPENROOM_BACKEND=ZRC \
  -DOPENROOM_BUILD_UI_TESTS=ON -DOPENROOM_ENABLE_EMBEDDED_OAUTH=OFF \
  -DOPENROOM_ENABLE_RTMS=OFF
cmake --build build-ui-reference --target test_ui openroom_native --parallel 2
QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software \
  QT_QUICK_CONTROLS_STYLE=Basic ./build-ui-reference/test_ui
```

## Earlier single display layout

The main window now includes the keypad, settings, SDK setup, and participant
gallery. On displays at least 1050 pixels wide, the idle lobby sits beside the
keypad. Smaller screens give the keypad the full content area. Top and bottom
bars are hidden. A floating settings gear opens meeting controls, audio setup,
backend logs, SDK status, and appliance settings. Advanced controls and the
end-call confirmation open inside the main window. The keypad returns after leaving.

Startup creates one appliance window on the primary screen. The backend console
continues capturing logs but appears only on request or initialization failure.
Legacy automation window targets and `--split` remain accepted. Settings now
offer kiosk mode and a single minimize action. The layout changes preserve the
Meeting SDK backend; the subsequent participant-video repair is described below.

## Participant video receiving repair

The Linux receiver now checks raw-recording permission and starts the raw-video
session before subscribing to participant cameras. It uses Zoom's actual
permission/start results instead of rejecting every feed when the legacy
`HasRawdataLicense()` flag is false. Host permission changes resume receiving;
revocation and session stops tear down renderers. The meeting screen explains
permission/start errors, and the receiver retries at five-second intervals.
Frames go to the image provider for display; no recording files are created.
Zoom's recording permission and participant notifications still apply.

UI checks use the production image provider to deliver a remote participant's
frame to the unified gallery and exercise the error notice appearing and clearing.

UI smoke tests cover the integrated layout at 1920×1080, 1280×720, 800×600, and
480×640; keypad input and the join contract; main audio/video/share controls;
advanced/end controls; return to the keypad; and a gallery with mock video.

The combined appliance work is published from branch `jetson-video-rendering`.

## Scope

- Dark-glass TV lobby adapted from the newer, pre-rollback UI.
- Removed the fabricated calendar/schedule and local whiteboard overlay.
- Removed the lobby's hard-coded meeting join and unsupported quick actions.
- Responsive controller navigation and scrollable dial/SDK setup screens.
- Separate passcode field, unchanged keypad focus behavior, and visual
  `123 4567 8901` meeting-number grouping.
- Backend logs are accessible from the header even during a meeting.
- Status labels show the existing backend state rather than claiming internet
  connectivity. SDK setup and meeting controls still use the working APIs.

The [device diagnostics](DEVICE_CHECKS.md) feature adds local camera and audio
checks plus user-initiated support-package installation. The native Meeting SDK
adapter handles incoming raw frames and permission changes for the gallery.

## Verification

Build with the existing ARM64 Meeting SDK and Qt 6 dependencies:

```sh
cmake -S . -B build-console -G Ninja -DOPENROOM_BACKEND=MEETING \
  -DOPENROOM_BUILD_CONSOLE_TESTS=ON -DOPENROOM_BUILD_UI_TESTS=ON \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build-console --parallel 2
ctest --test-dir build-console --output-on-failure
```

The UI test uses a fake room and generated video fixture. It makes no real
SDK calls and joins no meetings. It checks QML loading, idle views at two
controller sizes, TV lobby sizes, keypad focus, separate alphanumeric passcode,
the existing join argument contract, log-window access, and a participant
gallery. Optional screenshots: set `OPENROOM_UI_SCREENSHOTS` to an output folder
when running `test_ui` with the offscreen/software Qt environment.

Proprietary SDK binaries, build outputs, logs and credentials are excluded from
Git. Keep the existing SDK installation when rebuilding from this repository.
