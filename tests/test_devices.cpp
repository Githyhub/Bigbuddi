#include "DeviceDiagnostics.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTimer>
#include <QElapsedTimer>
#include <QThread>
#include <QtEndian>
#include <cmath>
#include <cstdio>
#include <cstdlib>

static void check(bool ok, const char *label)
{
    if (!ok) { fprintf(stderr, "FAIL: %s\n", label); std::exit(1); }
}
static void testInstallerScript(int updateCode, int installCode)
{
    QTemporaryDir temporary;
    check(temporary.isValid(), "installer fixture directory");
    const QString directory = temporary.path() + "/path with spaces and 'quote'";
    check(QDir().mkpath(directory), "installer argument path fixture");
    auto script = DeviceDiagnostics::installerScript({"alsa-utils", "v4l-utils"});
    check(script.contains("run /usr/bin/sudo /usr/bin/apt-get update") &&
          script.contains("install --no-remove --no-install-recommends -y alsa-utils v4l-utils"),
          "sudo update then allowlisted install");
    check(!script.contains("pkexec") && !script.contains("sudo -S"), "no pkexec or password via stdin");
    // Never run sudo or apt in tests. Replace BOTH commands with a fake shell
    // function; retain the exact production exit-status/logging/wait script.
    script.replace("run /usr/bin/sudo /usr/bin/apt-get", "run mock_apt");
    check(!script.contains("/usr/bin/sudo") && !script.contains("/usr/bin/apt-get"),
          "test scripts cannot invoke actual privileged package commands");
    const auto mock = QString("mock_apt() { printf 'MOCK %s\\n' \"$1\"; "
                              "if [ \"$1\" = update ]; then return %1; else return %2; fi; }\n")
                         .arg(updateCode).arg(installCode).toUtf8();
    script.replace("umask 077\n", "umask 077\n" + mock);
    const QString scriptPath = directory + "/test installer.sh";
    QFile file(scriptPath);
    check(file.open(QIODevice::WriteOnly) && file.write(script) == script.size(), "write mocked installer");
    file.close();
    QProcess process;
    auto env = QProcessEnvironment::systemEnvironment();
    env.remove("BASH_ENV"); env.remove("ENV");
    process.setProcessEnvironment(env);
    process.setStandardInputFile(QProcess::nullDevice());
    process.start("/bin/bash", {"--noprofile", "--norc", scriptPath, directory});
    check(process.waitForFinished(5000), "mocked installer completes");
    const int expected = updateCode ? updateCode : installCode;
    check(process.exitStatus() == QProcess::NormalExit && process.exitCode() == expected,
          "actual package command status preserved (not tee/terminal status)");
    QFile result(directory + "/result");
    check(result.open(QIODevice::ReadOnly) && result.readAll().trimmed().toInt() == expected,
          "installer reports completion via explicit status file");
    QFile log(directory + "/output.log");
    check(log.open(QIODevice::ReadOnly), "installer output log exists");
    const auto output = log.readAll();
    check(output.contains("MOCK update"), "update output retained");
    check(output.contains("MOCK install") == (updateCode == 0), "failed update skips installation");
    if (updateCode == 0 && installCode == 0 && qEnvironmentVariableIsSet("OPENROOM_TEST_INSTALL_TERMINAL")) {
        // Opt-in real desktop terminal smoke test, still only mock package
        // functions. No sudo, package installation, or actual password prompt.
        script.replace("read -r unused", "sleep 1");
        check(file.open(QIODevice::WriteOnly | QIODevice::Truncate) && file.write(script) == script.size(),
              "write real-terminal mock script");
        file.close(); result.close(); log.close();
        check(QFile::remove(directory + "/result"), "clear prior mock status");
        env.remove("LD_LIBRARY_PATH"); env.remove("LD_PRELOAD");
        env.remove("QT_PLUGIN_PATH"); env.remove("QT_QPA_PLATFORM_PLUGIN_PATH");
        env.remove("QML_IMPORT_PATH"); env.remove("QML2_IMPORT_PATH");
        process.setProcessEnvironment(env);
        const QString terminal = "/usr/bin/xfce4-terminal";
        process.start(terminal, DeviceDiagnostics::terminalArguments(terminal, scriptPath, directory));
        check(process.waitForFinished(7000) && process.exitCode() == 0, "real Xfce terminal runs mocked installer");
        check(result.open(QIODevice::ReadOnly) && result.readAll().trimmed() == "0",
              "terminal child really executed and returned success");
    }
}
static void testExternalTools()
{
    QTemporaryDir temporary;
    check(temporary.isValid(), "external tool fixture directory");
    for (const QString tool : {"cheese", "pavucontrol"}) {
        QFile file(temporary.path() + "/" + tool);
        check(file.open(QIODevice::WriteOnly), "create fake diagnostic tool");
        const QByteArray script = "#!/bin/sh\nprintf '%s|%s|%s|%s|%s|%s' \"$LD_LIBRARY_PATH\" \"$LD_PRELOAD\" \"$QT_PLUGIN_PATH\" \"$OPENROOM_MEETING_SDK_JWT\" \"$DISPLAY\" \"$DBUS_SESSION_BUS_ADDRESS\" > \"$OPENROOM_TOOL_FIXTURE/" + tool.toUtf8() + ".result\"\n";
        check(file.write(script) == script.size(), "write fake diagnostic tool");
        file.close();
        file.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    }
    const QList<QByteArray> names = {"PATH", "LD_LIBRARY_PATH", "LD_PRELOAD", "QT_PLUGIN_PATH",
                                    "OPENROOM_MEETING_SDK_JWT", "DISPLAY", "DBUS_SESSION_BUS_ADDRESS", "OPENROOM_TOOL_FIXTURE"};
    QList<QByteArray> previous;
    QList<bool> wasSet;
    for (const auto &name : names) { previous.append(qgetenv(name)); wasSet.append(qEnvironmentVariableIsSet(name.constData())); }
    qputenv("PATH", temporary.path().toUtf8() + ":" + qgetenv("PATH"));
    qputenv("LD_LIBRARY_PATH", "/sdk/private");
    qputenv("LD_PRELOAD", "/sdk/private/fixture.so");
    qputenv("QT_PLUGIN_PATH", "/sdk/plugins");
    qputenv("OPENROOM_MEETING_SDK_JWT", "fixture-token");
    qputenv("DISPLAY", ":fixture");
    qputenv("DBUS_SESSION_BUS_ADDRESS", "fixture-session");
    qputenv("OPENROOM_TOOL_FIXTURE", temporary.path().toUtf8());
    DeviceDiagnostics devices;
    check(devices.cheeseReady() && devices.pavucontrolReady(), "tool availability checks actual executables");
    check(!QFile::exists(temporary.path() + "/cheese.result") &&
          !QFile::exists(temporary.path() + "/pavucontrol.result"), "construction never launches diagnostic tools");
    devices.setMeetingActive(true);
    check(!devices.openCameraTest(), "Cheese blocked during meeting");
    check(devices.openAudioSettings(), "Volume Control can open during test call");
    devices.setMeetingActive(false);
    check(devices.openCameraTest(), "explicit Cheese launch works");
    for (const QString tool : {"cheese", "pavucontrol"}) {
        const QString path = temporary.path() + "/" + tool + ".result";
        QElapsedTimer timer;
        timer.start();
        while ((!QFile::exists(path) || QFileInfo(path).size() == 0) && timer.elapsed() < 3000) {
            QCoreApplication::processEvents();
            QThread::msleep(10);
        }
        QFile output(path);
        check(output.open(QIODevice::ReadOnly) && output.readAll() == "||||:fixture|fixture-session",
              "tool launch removes SDK paths/token and preserves desktop session");
    }
    for (int i = 0; i < names.size(); ++i) {
        if (wasSet[i]) qputenv(names[i], previous[i]); else qunsetenv(names[i]);
    }
}
int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const auto packages = DeviceDiagnostics::requiredPackages();
    check(packages.contains("cheese") && packages.contains("pavucontrol") &&
          !packages.contains("qml6-module-qtmultimedia"), "Cheese and Volume Control replace mandatory Qt preview");
    QByteArray installed;
    for (const auto &package : packages) installed += package.toUtf8() + ":arm64\tinstalled\n";
    check(DeviceDiagnostics::missingSupportPackages(installed).isEmpty(), "missing optional Qt preview does not require installation");
    check(DeviceDiagnostics::missingSupportPackages("cheese\tunpacked\npavucontrol\tinstalled\n").contains("cheese"),
          "unconfigured package is not treated as installed");
    testExternalTools();
    auto pulse = DeviceDiagnostics::parsePulseSources(
        "1\talsa_output.device.monitor\tmodule\tformat\tIDLE\n"
        "2\talsa_input.usb_mic\tmodule\tformat\tRUNNING\n"
        "broken\n");
    check(pulse.size() == 1 && pulse[0].toMap()["id"] == "alsa_input.usb_mic", "exclude loopback monitor sources");
    auto alsa = DeviceDiagnostics::parseAlsaCapture(
        "00-03: HDMI : HDMI : playback 1\n"
        "01-00: SoC Audio : : playback 1 : capture 1\n"
        "02-00: USB Audio : USB Audio : capture 1\n");
    check(alsa.size() == 2, "only capture-capable ALSA devices");
    check(alsa[0].toMap()["id"] == "plughw:2,0", "prefer USB microphone");
    QByteArray silence(3200, '\0');
    bool clipping = true;
    check(DeviceDiagnostics::pcmDb(silence, &clipping) == -60 && !clipping, "silence meter floor");
    QByteArray half(3200, '\0');
    for (int i = 0; i < half.size(); i += 2)
        qToLittleEndian<qint16>(16384, reinterpret_cast<uchar *>(half.data() + i));
    check(std::abs(DeviceDiagnostics::pcmDb(half, &clipping) + 6.0206) < 0.01 && !clipping, "real PCM RMS dBFS");
    qToLittleEndian<qint16>(-32768, reinterpret_cast<uchar *>(half.data()));
    DeviceDiagnostics::pcmDb(half, &clipping);
    check(clipping, "detect clipped sample including negative full scale");
    check(DeviceDiagnostics::pcmDb(QByteArray(1, '\xff')) == -60, "incomplete PCM sample safe");
    for (const auto &package : DeviceDiagnostics::requiredPackages()) {
        check(!package.contains("linux-") && !package.contains("nvidia") &&
              !package.contains("zoom") && !package.contains(' '), "fixed non-kernel/non-SDK package allowlist");
    }
    check(DeviceDiagnostics::installerScript({"evil; touch /tmp/unsafe", "linux-image-generic"}).isEmpty(),
          "reject non-allowlisted package commands");
    auto filtered = DeviceDiagnostics::installerScript({"alsa-utils", "evil; touch /tmp/unsafe", "alsa-utils"});
    check(!filtered.contains("evil") && filtered.contains("-y alsa-utils\n"), "filter and deduplicate package names");
    auto guiTools = DeviceDiagnostics::installerScript({"cheese", "pavucontrol", "qml6-module-qtmultimedia"});
    check(guiTools.contains("-y cheese pavucontrol\n") && !guiTools.contains("qml6-module-qtmultimedia"),
          "alternative tool installer excludes optional Qt dependency");
    const QString path = "/tmp/space and 'quote'/install.sh";
    auto xfce = DeviceDiagnostics::terminalArguments("/usr/bin/xfce4-terminal", path, "/tmp/private dir");
    check(xfce.contains("--disable-server") && xfce.contains("--execute") && xfce.contains(path),
          "Xfce new process with literal script argument");
    auto gnome = DeviceDiagnostics::terminalArguments("/usr/bin/gnome-terminal", path, "/tmp/private dir");
    check(gnome.contains("--wait") && gnome.contains("--") && gnome.contains(path), "GNOME waits for child");
    check(DeviceDiagnostics::terminalArguments("/usr/bin/unknown", path, "/tmp").isEmpty(), "unsupported terminal rejected");
    testInstallerScript(0, 0);
    testInstallerScript(100, 0);
    testInstallerScript(0, 42);
    testInstallerScript(1, 0);
    DeviceDiagnostics devices;
    check(!devices.micRunning() && !devices.installing(), "construction never activates devices/installer");
    devices.setMeetingActive(true);
    devices.startMicTest(0);
    devices.installSupport();
    check(!devices.micRunning() && !devices.installing(), "meeting blocks capture and installation");
    devices.setMeetingActive(false);
    devices.startMicTest(-1);
    check(!devices.micRunning(), "invalid microphone cannot start capture");
    // Read-only real startup probe. It may inspect devices/packages; never
    // presses Install and never opens a microphone or camera.
    QObject::connect(&devices, &DeviceDiagnostics::microphonesChanged, &app, [&] {
        check(!devices.checking(), "asynchronous probe finishes");
        check(!devices.micRunning() && !devices.installing(), "probe is read-only");
        app.quit();
    });
    QTimer::singleShot(10000, &app, [] { check(false, "probe timeout"); });
    devices.refreshSupport();
    app.exec();
    fprintf(stderr, "PASS: device parsing, PCM meter, capture gating, terminal arguments, mocked sudo installer success/failure, and read-only startup probe.\n");
}
