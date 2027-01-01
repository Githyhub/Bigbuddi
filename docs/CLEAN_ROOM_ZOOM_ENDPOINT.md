# Clean-room Zoom endpoint assessment

## Objective

Evaluate whether OpenRoom can move from a Zoom Rooms Controller SDK client to a self-contained meeting endpoint without copying private Zoom Rooms code or bypassing Zoom licensing, signing, authentication, or device certification.

## Local reference examined

The reference installation under `C:\Users\HotCoolCute\Documents\ZoomBuddi` is Zoom Rooms for Windows 7.1.7.8297.

Observed facts:

- `ZoomRooms.exe`, `Controller.exe`, `zrc_sdk.dll`, and `zoom_meeting_bridge.dll` have valid Zoom Communications signatures.
- The installation contains roughly 560 files and 1.33 GB of binaries and resources.
- `ZoomRooms.exe` is a relatively small launcher and module host rather than a self-contained meeting implementation.
- Its manifest and imports show a private, version-coupled component graph including `zVideoApp`, `zVideoUI`, `zRenderEngine`, `zWebService`, `zNet`, `zData`, `ZRCONFSDK`, `ZRPTSDK`, `zrc_sdk`, hardware services, WebView, NDI, codecs, and internal messaging.
- The folder contains no supported Zoom Rooms endpoint SDK headers, import libraries, source project, or stable public ABI.
- The existing Ghidra export exposes launcher/module-host structure and internal symbol names, but it is not a buildable or reusable Zoom Rooms codebase.

## Conclusion

The Zoom Rooms Controller SDK cannot become the room endpoint. The private Windows Zoom Rooms modules should not be copied, linked, patched, or reimplemented from decompiled code. They are signed, proprietary, tied to private authentication and IPC contracts, and are not a supported Linux or ARM SDK.

There are two legitimate product outcomes:

1. **Official Zoom Room** — run Zoom's supported Zoom Rooms Client and use OpenRoom as its third-party controller.
2. **Room-like Zoom meeting endpoint** — replace the ZRC backend with the public Zoom Meeting SDK for Linux. This endpoint can join standard Zoom meetings and control local audio/video, but it is not registered, managed, licensed, or certified as a Zoom Room.

## Meeting SDK migration track

### Required inputs

- A Zoom Marketplace General App with **Embed → Meeting SDK** enabled.
- The current Linux Meeting SDK package matching the target CPU architecture.
- A server-side SDK JWT issuer. The SDK secret must never be embedded in the appliance.
- ZAK or OBF tokens for flows that act on behalf of a licensed Zoom user.
- Confirmation of the deployment target: x86_64 Ubuntu or ARM64 Ubuntu. Cross-architecture emulation is not supported for production media.

Place the downloaded SDK under:

```text
third_party/zoom-meeting-sdk/
├── h/
├── libmeetingsdk.so
├── other lib*.so files
└── qt_libs/
```

### Backend work

1. Add a `MeetingSDKAdapter` implementing the room commands currently exposed by `RoomEngine`.
2. Initialize with `InitSDK`, create `IAuthService`, and authenticate using a short-lived SDK JWT obtained from a backend service.
3. Create `IMeetingService`, register meeting callbacks, and implement join/start/leave operations.
4. Replace ZRC callback state with Meeting SDK participant, audio, video, sharing, and meeting-status callbacks.
5. Drive camera and microphone selection through Meeting SDK device APIs.
6. Render supported Meeting SDK UI or implement the documented Linux custom/raw-data rendering path in the TV window.
7. Preserve the desk controller and ZR-CSAPI bridge, but route commands to `MeetingSDKAdapter` instead of `ZRCSDKAdapter`.

### Security requirements

- Never store SDK secrets, account credentials, activation codes, ZAKs, or OBF tokens in source, QML, package files, or logs.
- Fetch short-lived tokens over TLS from an authenticated service.
- Validate meeting numbers and treat passcodes as secrets.
- Bind the local automation API to loopback by default or add authentication and TLS before exposing it to the LAN.
- Display all Zoom-required legal notices and consent UI.

## Functional differences from Zoom Rooms

The Meeting SDK migration can provide a dedicated conference appliance experience, but the following Zoom Rooms capabilities do not automatically transfer:

- Zoom Rooms activation and room licensing
- Zoom Rooms admin/device-management identity
- Native Zoom Rooms controller pairing
- Room calendar/resource management
- Zoom Rooms digital signage and workspace reservation
- Certified appliance or hardware-partner status
- Feature parity with the private Zoom Rooms client

These capabilities require Zoom's official Zoom Rooms product or an applicable Zoom partner agreement.

## Current implementation status

Zoom Meeting SDK for Linux ARM64 7.1.5.4434 is now staged under `third_party/zoom-meeting-sdk`. OpenRoom has a selectable `MEETING` backend implementing SDK initialization, short-lived JWT authentication, anonymous meeting join, meeting callbacks, leave/end, VoIP join, and local mute/video controls.

The native code path compiles against the supplied 7.1.5 headers. The shared library is AArch64, so runtime validation cannot be performed in the current x86_64 WSL environment; it must be tested on an ARM64 Linux target. Participant video rendering, screen sharing, device selection, host ZAK start flow, and production token refresh remain later endpoint phases.
