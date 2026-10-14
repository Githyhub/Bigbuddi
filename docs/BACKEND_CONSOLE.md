# Backend console

The single-display application opens **OpenRoom - Backend Console** on request with **Backend logs** in the floating settings gear menu or **Ctrl+Shift+L**. Close that window to hide it. Logs are captured from startup even while the console is hidden. This is a read-only log viewer, not an operating-system shell.

It captures application and native SDK stdout/stderr, including authentication progress, SDK error codes, join acceptance versus actual meeting status, participant counts, video subscriptions, and the first usable video frame. SDK-internal encrypted log files are separate from this output.

- **Follow tail** keeps the newest output visible. Turn it off to read older entries.
- Select text to copy a line, or use **Copy all** for the retained history.
- **Clear view** clears the window only; it never deletes the log file.
- The window retains the latest 2,000 lines and processes output in batches to limit GUI work. Video frames are not logged individually.

The popup masks JWTs and common labeled credential fields. Added application messages never print meeting numbers, passcodes, Client IDs, Client Secrets, or tokens. Native output saved to `backend-console.log` is raw diagnostic output, protected by owner-only file permissions (`0600`); review it before sharing because unknown native messages cannot be guaranteed free of sensitive data.

On the Jetson beta the file is `/home/jetson/beta old test/logs/backend-console.log`. Older sessions remain in this file; the window starts at the current session. Files larger than 5 MiB are rotated on the next startup. Existing `openroom.log` remains available as the application-only log.

If backend initialization fails, the console stays open so the failure can be read. Closing it then exits the failed application.

To run the automated capture/redaction/QML/clipboard tests, configure CMake with `-DOPENROOM_BUILD_CONSOLE_TESTS=ON`, build, and run `ctest --test-dir <build-directory> --output-on-failure`.
