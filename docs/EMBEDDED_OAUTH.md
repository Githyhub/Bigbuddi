# Zoom OAuth in Firefox or the default browser

**Authorize with Zoom** opens Firefox or the system default browser.
On Linux the bundled Firefox at
`~/.local/share/openroom/browser/current/firefox` is preferred. Otherwise the
launcher tries the system default browser through `xdg-open`, then installed
Firefox/Chromium executables. The existing loopback callback, PKCE verifier,
state check, and five-minute authorization timeout are retained.

The browser receives a clean desktop environment without Meeting SDK library
paths, SDK JWTs, or remote-debugging settings. Its window belongs to the user;
completing or cancelling OAuth does not close Firefox. Closing the browser tab
alone cannot notify the app to cancel; the pending request times out normally.

## Build and install

On Ubuntu (including Jetson ARM64):

```bash
sudo apt-get install qt6-webengine-dev qt6-webengine-dev-tools libqt6webenginecore6-bin
cmake -S . -B build-arm64 -G Ninja -DOPENROOM_BACKEND=MEETING
cmake --build build-arm64
```

Install Firefox or configure a working default browser for OAuth.

The legacy `OPENROOM_ENABLE_EMBEDDED_OAUTH` build option controls the
WebEngine sign-in helper. External-browser OAuth works with either setting, and
`OPENROOM_OAUTH_BROWSER_HELPER` does not override OAuth routing.

## Public Client ID

This build defaults to the user-provided Public Client ID:

```text
3U2ZO5XnSaOA13AJ4lVm1g
```

Override it when configuring another deployment:

```bash
cmake -S . -B build-arm64 -DOPENROOM_PUBLIC_OAUTH_CLIENT_ID=YOUR_PUBLIC_CLIENT_ID
```

A saved `oauth/clientId` in the existing `ZoomLab/OpenRoom` settings takes
precedence. This is a public identifier, not a Client Secret. Including it does
not authorize the app or bypass user consent. Refresh tokens stay in the keyring
and are associated with the Client ID that obtained them. An old, unbound token
is not automatically adopted when the bundled default is first used.

**Remove Zoom authorization** also disables the bundled default in local
settings, preserving the user's explicit removal across restarts. Saving a
Public Client ID enables OAuth again.

## Browser behavior

- The initial URL must be Zoom's `/oauth/authorize` HTTPS endpoint with PKCE S256,
  a state value, and the app's exact loopback redirect.
- The complete authorization URL is passed as one argument to the browser,
  preserving its query parameters. It is not printed by the launcher.
- The external browser handles sign-in, SSO, CAPTCHA, certificates, tabs, and its
  normal cookie/profile settings. The app does not automate consent or password entry.
- The existing backend accepts only its exact loopback callback with matching
  state and exchanges the code using the in-memory PKCE verifier.
- Tokens and SDK-specific library paths are removed from the browser environment.

A live sign-in with the intended account is needed to confirm account settings
and redirects. See [Zoom OAuth documentation](https://developers.zoom.us/docs/integrations/oauth/).

## Tests

Enable `OPENROOM_BUILD_UI_TESTS=ON` and run CTest. Launcher tests verify Firefox
selection, default-browser fallback, complete PKCE URL transport, sanitized
environment, clean failure without a browser, and public-ID/token binding. The
legacy helper's isolated WebEngine test remains as regression coverage; it does
not represent the active OAuth launch path.
