# Experimental web meeting gallery

On `experiment/web-meeting-gallery`, **Join** opens a Bigbuddi window with the
Zoom Web Meeting SDK Client View. Zoom draws its participant gallery in Qt
WebEngine. The browser joins as the only Bigbuddi participant for that request.
This path avoids native raw-video subscriptions and local-recording permission
for display. Zoom still controls admission, sign-in, and cross-account meeting
access.

## Build and use

1. Install Qt 6 WebEngine development packages and the other [native build
   prerequisites](../README.md).
2. On a Linux ARM64 Bigbuddi appliance, configure and build the Meeting SDK
   backend:

   ```sh
   cmake -S . -B build-arm64 -G Ninja -DOPENROOM_BACKEND=MEETING
   cmake --build build-arm64
   ./run.sh
   ```

3. In **Account settings**, save the Meeting SDK Client ID and Client Secret for
   your own Zoom app. The native process uses the existing secure credential store
   to sign an attendee JWT. The HTML engine receives the signed JWT and meeting
   details in memory.
4. Enter the meeting number and passcode from **Join**, then select **Join
   meeting** in the viewer. Use Zoom's controls for in-meeting actions and
   **Return to Bigbuddi** to close the viewer.

The Web Meeting SDK loads from Zoom's CDN. Some meetings require additional
attendee authorization or registration. The preview supplies a signed attendee
JWT and the meeting passcode.

## Validation

Enable `OPENROOM_BUILD_UI_TESTS=ON` to run the JavaScript smoke test with Node.js.
It exercises gallery initialization, attendee join parameters, and retry
behavior without joining a live meeting. The Qt helper can be compiled on
Linux x64 for development. Confirm the embedded Chromium version and media
support on the intended Jetson before relying on live video.

[Zoom Client View](https://developers.zoom.us/docs/meeting-sdk/web/client-view/) ·
[Browser support](https://developers.zoom.us/docs/meeting-sdk/web/browser-support/) ·
[Meeting SDK authorization](https://developers.zoom.us/docs/meeting-sdk/auth/)
