# Experimental RTMS native video

The optional RTMS receiver uses Zoom's C++ SDK to receive active-speaker video,
decodes H.264 with FFmpeg (25 fps requested, 720p), and displays `QImage` frames
through the existing Qt image provider. No recording file is written. JPEG at
5 fps is available for initial connectivity checks.

## SDK and build

The RTMS experiment builds the preview and its smoke and loopback tests by
default. Use `tools/download-rtms-sdk.sh` on Linux x64 before configuring CMake.

The pinned package is [linux-1.0.4, dated 2026-03-19](https://github.com/zoom/rtms-sdk-cpp/releases/tag/linux-1.0.4).
It contains `h/rtms_sdk.h`, `h/rtms_common.h`, `h/rtms_csdk.h`, and `librtmsdk.so.0`.
SDK files are downloaded locally and excluded from Git.

**The published Linux library is x86-64, not Jetson ARM64.** CMake checks the ELF
machine field and refuses a mismatched library. To run directly on a Jetson,
obtain a Linux ARM64 SDK from Zoom and pass its directory using
`-DOPENROOM_RTMS_SDK_ROOT=/path/to/sdk`. The macOS ARM64 binary cannot be used.

On Linux x64 (Ubuntu):

```bash
sudo apt-get install qt6-base-dev qt6-declarative-dev qt6-tools-dev \
  qml6-module-qtquick qml6-module-qtquick-window qml6-module-qtquick-layouts \
  qml6-module-qtquick-controls qml6-module-qtquick-templates qml6-module-qtqml-workerscript \
  pkg-config libavcodec-dev libavutil-dev libswscale-dev ffmpeg ca-certificates
bash tools/download-rtms-sdk.sh
cmake -S . -B build-rtms -G Ninja -DOPENROOM_BACKEND=ZRC \
  -DOPENROOM_ENABLE_RTMS=ON -DOPENROOM_BUILD_RTMS_TESTS=ON
cmake --build build-rtms --target openroom_rtms_preview test_rtms
ctest --test-dir build-rtms --output-on-failure
```

The standalone preview does not instantiate the ZRC or Meeting SDK backend;
`ZRC` above avoids requiring native Meeting SDK credentials/libraries just to test
RTMS. Start the **exact binary** below; `run.sh` may prefer another existing build.

## Authorized session input

RTMS requires an authorized Zoom app with video scopes, account credits, and the
host's permission to access meeting content. It cannot connect using only a
meeting number/passcode. See [Zoom's RTMS setup](https://developers.zoom.us/docs/rtms/meetings/getting-started/)
and [host/participant experience](https://developers.zoom.us/docs/rtms/meetings/ux-overview/).

Your trusted webhook backend receives `meeting.rtms_started`. From its
`payload.object`, obtain `meeting_uuid`, `rtms_stream_id`, and `server_urls`.
Compute the signature on that backend:

```text
hex(HMAC-SHA256(client_secret, client_id + "," + meeting_uuid + "," + rtms_stream_id))
```

Transfer those values to a private local JSON file (permissions `0600`):

```json
{
  "meeting_uuid": "FROM_WEBHOOK",
  "meeting_number": "12345678901",
  "rtms_stream_id": "FROM_WEBHOOK",
  "server_urls": "wss://SIGNALING_HOST_FROM_WEBHOOK",
  "signature": "SIGNATURE_FROM_YOUR_BACKEND",
  "codec": "h264",
  "ca_file": "/etc/ssl/certs/ca-certificates.crt"
}
```

The receiver requires TLS certificate verification and never logs the session
descriptor or signature. It does not implement a public webhook server or store
the app's client secret. `meeting_number` binds the descriptor to the meeting
joined in the main app; the standalone preview does not need that binding.

```bash
./build-rtms/openroom_rtms_preview --session /private/current-rtms-session.json
```

Use `"codec": "jpeg"` for a 5-fps JPEG test. **Reconnect video** reloads the file;
update it after RTMS stops/restarts and supplies a new stream ID. This prototype
does not reconnect automatically or provision/authorize/start an RTMS stream.

## Main application

Build with `-DOPENROOM_BACKEND=MEETING -DOPENROOM_ENABLE_RTMS=ON`. With a matching
Linux ARM64 RTMS library, the Jetson can keep the native Meeting SDK for camera,
microphone, meeting participation, and controls while displaying RTMS video:

```bash
OPENROOM_VIDEO_SOURCE=rtms \
OPENROOM_RTMS_SESSION_FILE=/private/current-rtms-session.json \
./build-rtms/openroom_native
```

The receiver starts when the Meeting SDK reports `IN_MEETING` and stops when the
meeting ends. The signed descriptor's `meeting_number` must match the joined
meeting. In this mode the app skips native raw-video subscriptions,
`StartRawRecording`, and the local-recording join-token request. A dedicated
active-speaker pane replaces the participant gallery; RTMS participant IDs are
not assumed to equal Meeting SDK IDs. The native microphone/camera controls still
use the Meeting SDK. Without `OPENROOM_VIDEO_SOURCE=rtms`, existing behavior stays
the same. A build without RTMS refuses RTMS mode instead of silently recording.

## Limits and validation

- [RTMS supplies the active speaker or one selected participant](https://developers.zoom.us/docs/rtms/meetings/video-single-stream/),
  not nine simultaneous independent camera feeds. This prototype uses the active speaker.
- Video only is requested. Incoming audio, screen sharing, and participant selection are not integrated.
- SDK polling and decoding run on a worker; a bounded latest-frame mailbox avoids
  accumulating video frames on the UI event queue. Decoded pixels are owned by Qt.
- Pause/disconnect/leave clears the displayed image. A video-off gap may retain
  the last image until the stream changes or stops; no custom participant state tracking is added yet.
- Tests initialize/configure/create/release the **real downloaded SDK** without
  connecting to Zoom, decode JPEG and fragmented H.264 fixtures, and verify delivery into
  the real image provider. Local TLS/WebSocket gateway tests also send synthetic
  JPEG and H.264 through the real SDK's video callback and receiver worker. UI
  tests cover the RTMS pane, image delivery, disconnect state, and reconnect button.
  A live Zoom session still needs current authorized
  webhook parameters; these tests do not establish live meeting compatibility.
- The existing Debian packaging script does not yet bundle RTMS or declare FFmpeg
  dependencies. Use the development build for this experiment.
