# Camera / microphone checks

Open Settings and use the Camera & Microphone Test section. **Open Cheese**
launches the webcam tester, and **Open Volume Control** launches pavucontrol.
Neither tool opens automatically. They inherit the desktop session, with SDK
library/plugin paths and the temporary JWT removed from their environment.

In Cheese, choose the webcam and resolution in Preferences and check the live
preview. Cheese can save photos/videos when you use its own capture controls;
OpenRoom does not trigger recording. Close Cheese before joining a meeting or
using another camera preview. Cheese opens independently of OpenRoom, so it
stays open until you close it. OpenRoom blocks launching it during a meeting.
See the [GNOME Cheese project](https://wiki.gnome.org/Apps%282f%29Cheese.html).

On Jetson R32 systems with an Ubuntu 22.04 userspace, the system `libdrm.so.2`
may point at NVIDIA's legacy NVDC shim. The deployed appliance uses user-local
Cheese and Webcamoid launchers with the standard Mesa `libdrm`, software display
rendering, and the software JPEG decoder. This avoids the OpenGL-context crash
and the old NVIDIA JPEG decoder's format-negotiation failure without replacing
the kernel UVC driver or changing system library links.

In PulseAudio Volume Control, use **Input Devices** to unmute the webcam's
built-in microphone, adjust its level, and set it as the fallback input.
During a test call or recording, use **Recording** to choose that microphone
for the active application's capture stream. The floating settings gear's
**Audio setup / Volume Control** button opens pavucontrol while a call is active. Setting the
fallback does not necessarily reroute an existing stream; inspect that stream
in Recording. See [PulseAudio default devices](https://wiki.freedesktop.org/www/Software/PulseAudio/Documentation/User/DefaultDevice/)
and the [PulseAudio FAQ](https://wiki.freedesktop.org/www/Software/PulseAudio/FAQ/).

The built-in microphone meter remains available. It does not record files,
stream to Zoom, or change Meeting SDK settings. Leaving Settings or entering
a meeting stops this test; it also stops automatically after 60 seconds.
The existing Qt camera preview is optional and off by default. If its module
is already installed, select **Show optional built-in camera preview**, then
press Start. Opening Cheese unloads that preview to release the camera.

## Startup installation prompt

On each launch OpenRoom checks installed support packages and kernel device
nodes without opening the camera or microphone. If support packages are
missing it asks **Install camera and microphone support?**

- **No**: installs nothing; the normal meeting interface remains usable.
- **Yes**: opens Xfce Terminal (or GNOME Terminal), runs `sudo apt-get update`,
  then `sudo apt-get install --no-remove --no-install-recommends -y` with only
  missing packages from this fixed allowlist:
  `cheese`, `pavucontrol`, `alsa-utils`, `pulseaudio-utils`, `v4l-utils`.
  The Qt Multimedia preview package is no longer required or installed by this
  path, so its absence does not block the alternative tools.
- Enter your Ubuntu password directly in the terminal when sudo asks (typing
  is hidden). OpenRoom does not handle, store, or log the password. Normal sudo
  authorization is required; no credentials are embedded or typed automatically.
- No kernel, firmware, Jetson BSP, or SDK packages are requested. Apt is told
  not to remove packages. Output is visible in the terminal and Backend logs.
  Press Enter to close the terminal after completion. OpenRoom automatically
  rescans after a successful install; it does not mistake a launched terminal
  for a completed install. A failed update prevents the install step.
- Cancellation, offline apt errors, missing sudo or desktop terminals,
  permissions, busy devices, and absent hardware are reported rather than
  treated as successful installation. You can retry from Settings.
- The last apt/dpkg/sudo error is also shown in Settings. A selectable manual
  install command is available there, including when no supported graphical
  terminal is installed. Changing diagnostic tools does not repair a broken
  apt index, repository, network connection, or package-manager lock; resolve
  the reported package-manager error before retrying.
- The installer no longer uses `pkexec`. This avoids its missing-setuid error,
  but does not repair unsafe system permissions. Restore those separately from
  trusted Ubuntu packages; never enable setuid on a world-writable executable.
- The installation terminal is independent of OpenRoom's lifetime, so closing
  the app does not kill apt/dpkg mid-operation. Private `openroom-support-*`
  temporary directories retain output and exit status for troubleshooting.

The tested Jetson already has UVC camera and USB audio kernel support.
Generic USB webcams/microphones normally use these kernel drivers.
Packages cannot manufacture a missing or incompatible board-specific driver:
CSI cameras and other proprietary devices may need the board vendor's
matching driver/BSP. OpenRoom intentionally does not install a generic kernel
over a Jetson kernel.

## Implementation

`DeviceDiagnostics` is independent of `RoomEngine`, JWT/authentication,
Meeting SDK adapters, CSAPI, and participant/video processing. Main only
registers its QML context, schedules a read-only startup check, and forwards
the existing in-meeting notification as a safety gate.

The optional camera component loads Qt Multimedia lazily so the main app,
Cheese launch button, and install popup work without that module. It uses
[Camera](https://doc.qt.io/qt-6/qml-qtmultimedia-camera.html),
[MediaDevices](https://doc.qt.io/qt-6/qml-qtmultimedia-mediadevices.html) and a
CaptureSession / VideoOutput local preview. It prefers a native format near
640×480. No ImageCapture or MediaRecorder is created.

The microphone meter reads 16 kHz mono signed-16-bit PCM from `parec`
(PulseAudio) or `arecord` (ALSA), calculates real RMS dBFS and clipping, then
discards the bytes. Output-monitor sources are excluded. No synthetic
microphone level from the meeting backend is used.

Tests cover installation consent using a fake installer, the Cheese/pavucontrol
package allowlist, optional-preview independence, sanitized external launches
using fake executables, call-time audio setup, device parsing, real PCM meter
calculations, clipping, meeting/capture gating, and a read-only package/device
probe. Tests never install packages, open real diagnostic applications, or
start physical camera/microphone capture. This change has desktop-emulation
validation; its installation and hardware behavior still require a Jetson test.
