# Zoom Meeting SDK bundle

This directory contains the user-supplied Zoom Meeting SDK for Linux ARM64 version 7.1.5.4434.

Key paths:

- `h/` — public C++ SDK headers
- `libmeetingsdk.so` — AArch64 shared library
- `qt_libs/`, `libglib2/`, `json/`, and `images/` — runtime support assets
- `imjs/imjs.zip` — SDK JavaScript support archive
- `release_info/README.md` — upstream documentation and license links

Configure OpenRoom with `-DOPENROOM_BACKEND=MEETING`. The native library can only link and run on ARM64 Linux. An x86_64 build uses a non-functional host fallback, while the `meeting_sdk_native_header_check` build target validates the native adapter against these exact headers.

Do not add SDK credentials here. At runtime, provide a short-lived SDK JWT using `OPENROOM_MEETING_SDK_JWT` and keep the SDK secret on a secure backend service.
