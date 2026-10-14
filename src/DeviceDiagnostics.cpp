#include "DeviceDiagnostics.h"
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtEndian>
#include <algorithm>
#include <cmath>

namespace {
QByteArray readFile(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.read(1024 * 1024) : QByteArray();
}
}

QStringList DeviceDiagnostics::requiredPackages()
{
    return {"cheese", "pavucontrol", "alsa-utils", "pulseaudio-utils", "v4l-utils"};
}
QStringList DeviceDiagnostics::missingSupportPackages(const QByteArray &output)
{
    auto missing = requiredPackages();
    for (const auto &line : QString::fromUtf8(output).split('\n')) {
        const auto fields = line.split('\t');
        if (fields.size() == 2 && fields[1] == "installed")
            missing.removeAll(fields[0].section(':', 0, 0));
    }
    return missing;
}
QByteArray DeviceDiagnostics::installerScript(const QStringList &packages)
{
    QStringList approved;
    for (const auto &package : requiredPackages())
        if (packages.contains(package)) approved.append(package);
    if (approved.isEmpty()) return {};
    // No user-provided shell text: package names come only from the allowlist.
    // sudo reads the password directly from /dev/tty, never from the app or log.
    QByteArray script = R"SH(#!/bin/bash
umask 077
directory=${1:?Missing private installer directory}
log="$directory/output.log"
result="$directory/result"
trap 'printf "130\n" > "$result"; exit 130' HUP INT TERM
run() {
    { printf '\n$'; printf ' %q' "$@"; printf '\n'; } | /usr/bin/tee -a "$log"
    "$@" 2>&1 | /usr/bin/tee -a "$log"
    local command_status=${PIPESTATUS[0]}
    return "$command_status"
}
printf 'OpenRoom Cheese / PulseAudio Volume Control installation\nEnter your Ubuntu password at the sudo prompt (typing is hidden).\nNo password is collected or stored by OpenRoom.\n\n'
run /usr/bin/sudo /usr/bin/apt-get update
install_status=$?
if [ "$install_status" -eq 0 ]; then
    run /usr/bin/sudo /usr/bin/apt-get install --no-remove --no-install-recommends -y )SH";
    script += approved.join(' ').toUtf8();
    script += R"SH(
    install_status=$?
fi
if [ "$install_status" -eq 0 ]; then
    printf '\nSupport installation completed. OpenRoom will rescan the packages.\n' | /usr/bin/tee -a "$log"
else
    printf '\nInstallation failed or was cancelled (code %s). Review the output above.\n' "$install_status" | /usr/bin/tee -a "$log"
fi
printf '%s\n' "$install_status" > "$result.tmp"
/usr/bin/mv -- "$result.tmp" "$result"
printf '\nPress Enter to close this terminal.\n'
read -r unused
exit "$install_status"
)SH";
    return script;
}
QStringList DeviceDiagnostics::terminalArguments(const QString &program, const QString &script,
                                                 const QString &directory)
{
    QStringList args;
    if (program.endsWith("/xfce4-terminal"))
        args = {"--disable-server", "--title=OpenRoom support installation", "--execute"};
    else if (program.endsWith("/gnome-terminal"))
        args = {"--wait", "--window", "--title=OpenRoom support installation", "--"};
    else return {};
    args.append({"/bin/bash", "--noprofile", "--norc", script, directory});
    return args;
}
QVariantList DeviceDiagnostics::parsePulseSources(const QByteArray &output)
{
    QVariantList result;
    for (const auto &line : QString::fromUtf8(output).split('\n')) {
        const auto fields = line.split('\t');
        if (fields.size() < 2 || fields[1].isEmpty() || fields[1].endsWith(".monitor")) continue;
        result.append(QVariantMap{{"id", fields[1]}, {"label", fields[1]}, {"backend", "pulse"}});
    }
    return result;
}
QVariantList DeviceDiagnostics::parseAlsaCapture(const QByteArray &output)
{
    QVariantList usb, other;
    const QRegularExpression pattern(R"(^\s*(\d+)-(\d+):\s*([^:]+).*capture\s+[1-9])");
    for (const auto &line : QString::fromUtf8(output).split('\n')) {
        auto match = pattern.match(line);
        if (!match.hasMatch()) continue;
        QVariantMap device{{"id", QString("plughw:%1,%2").arg(match.captured(1).toInt()).arg(match.captured(2).toInt())},
                           {"label", match.captured(3).trimmed()}, {"backend", "alsa"}};
        device["label"] = device["label"].toString() + " (" + device["id"].toString() + ")";
        if (match.captured(3).contains("USB", Qt::CaseInsensitive)) usb.append(device);
        else other.append(device);
    }
    usb.append(other);
    return usb;
}
double DeviceDiagnostics::pcmDb(const QByteArray &pcm, bool *clipping)
{
    double sum = 0;
    bool clipped = false;
    const auto count = pcm.size() / 2;
    for (qsizetype i = 0; i < count; ++i) {
        const auto sample = qFromLittleEndian<qint16>(reinterpret_cast<const uchar *>(pcm.constData() + i * 2));
        sum += double(sample) * sample;
        clipped |= std::abs(int(sample)) >= 32700;
    }
    if (clipping) *clipping = clipped;
    if (!count || sum == 0) return -60;
    return std::clamp(20 * std::log10(std::sqrt(sum / count) / 32768.0), -60.0, 0.0);
}
QProcessEnvironment DeviceDiagnostics::utilityEnvironment() const
{
    auto environment = QProcessEnvironment::systemEnvironment();
    // SDK-private library paths must not leak into host audio/package utilities.
    for (const QString name : {"LD_LIBRARY_PATH", "LD_PRELOAD", "QT_PLUGIN_PATH",
                              "QT_QPA_PLATFORM_PLUGIN_PATH", "QML_IMPORT_PATH", "QML2_IMPORT_PATH",
                              "OPENROOM_MEETING_SDK_JWT", "BASH_ENV", "ENV"})
        environment.remove(name);
    environment.insert("LC_ALL", "C");
    return environment;
}
DeviceDiagnostics::DeviceDiagnostics(QObject *parent) : QObject(parent)
{
    for (auto *process : {&m_probe, &m_capture})
        process->setProcessEnvironment(utilityEnvironment());
    connect(&m_probe, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
            [this](int, QProcess::ExitStatus) {
        const auto output = m_probe.readAllStandardOutput();
        if (m_probePhase == 1) {
            m_missing = missingSupportPackages(output);
            QStringList installed;
            for (const auto &line : QString::fromUtf8(output).split('\n')) {
                const auto fields = line.split('\t');
                if (fields.size() == 2 && fields[1] == "installed")
                    installed.append(fields[0].section(':', 0, 0));
            }
            // Qt preview is optional: its absence must not block Cheese setup.
            m_cameraReady = installed.contains("qml6-module-qtmultimedia")
                           && installed.contains("gstreamer1.0-plugins-base")
                           && installed.contains("gstreamer1.0-plugins-good");
            refreshMicrophones();
        } else {
            m_microphones = parsePulseSources(output);
            if (m_microphones.isEmpty()) m_microphones = parseAlsaCapture(readFile("/proc/asound/pcm"));
            finishProbe();
        }
    });
    connect(&m_probe, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart) return;
        if (m_probePhase == 1) {
            m_missing = requiredPackages();
            m_cameraReady = false;
        }
        m_microphones = parseAlsaCapture(readFile("/proc/asound/pcm"));
        finishProbe();
    });
    connect(&m_capture, &QProcess::started, this, [this] {
        if (!m_captureRequested || m_meetingActive) { stopMicTest(); return; }
        m_micRunning = true;
        m_micStatus = "Listening locally. Speak into the selected microphone; no audio is saved or sent.";
        m_meter.start(100);
        m_testLimit.start(60000);
        m_noData.start(5000);
        emit micChanged();
        qInfo() << "[Devices][Mic] Local input-level test started (60-second limit).";
    });
    connect(&m_capture, &QProcess::readyReadStandardOutput, this, &DeviceDiagnostics::readMic);
    connect(&m_capture, &QProcess::readyReadStandardError, this, [this] {
        m_error += m_capture.readAllStandardError();
        if (m_error.size() > 4096) m_error = m_error.right(4096);
    });
    connect(&m_capture, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
            [this](int code, QProcess::ExitStatus) {
        const bool unexpected = m_micRunning;
        m_micRunning = false;
        m_captureRequested = false;
        m_meter.stop(); m_testLimit.stop(); m_noData.stop();
        m_level = 0; m_db = -60;
        if (unexpected) {
            m_micStatus = "Microphone capture stopped (code " + QString::number(code) + "). "
                          + QString::fromUtf8(m_error).trimmed();
            qWarning().noquote() << "[Devices][Mic]" << m_micStatus;
        }
        emit micChanged();
    });
    connect(&m_capture, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart) return;
        m_captureRequested = false;
        m_micStatus = "Could not start microphone capture: " + m_capture.errorString();
        emit micChanged();
    });
    connect(&m_meter, &QTimer::timeout, this, [this] {
        m_db = m_samples && m_power > 0
            ? std::clamp(20 * std::log10(std::sqrt(m_power / m_samples) / 32768.0), -60.0, 0.0) : -60;
        m_level = int((m_db + 60) / 60 * 100);
        emit micChanged();
        m_power = 0; m_samples = 0; m_clipping = false;
    });
    m_noData.setSingleShot(true);
    connect(&m_noData, &QTimer::timeout, this, [this] {
        m_micStatus = "No recent microphone samples received. Check device permissions or whether another app is using it.";
        emit micChanged();
    });
    m_testLimit.setSingleShot(true);
    connect(&m_testLimit, &QTimer::timeout, this, &DeviceDiagnostics::stopMicTest);
    connect(&m_installPoll, &QTimer::timeout, this, &DeviceDiagnostics::pollInstaller);
}
DeviceDiagnostics::~DeviceDiagnostics()
{
    // The detached installation terminal survives app exit. Never kill apt/dpkg
    // during a package operation or remove its working directory underneath it.
    for (auto *process : {&m_capture, &m_probe}) {
        if (process->state() != QProcess::NotRunning) {
            process->terminate();
            if (!process->waitForFinished(300)) { process->kill(); process->waitForFinished(300); }
        }
    }
}
bool DeviceDiagnostics::canInstall() const
{
    return QFile::exists("/usr/bin/sudo") && QFile::exists("/usr/bin/apt-get")
        && QFile::exists("/bin/bash") && QFile::exists("/usr/bin/tee") && !terminalProgram().isEmpty()
        && !m_checking && !m_installing && !m_meetingActive && !m_missing.isEmpty();
}
QString DeviceDiagnostics::terminalProgram() const
{
    for (const QString program : {"/usr/bin/xfce4-terminal", "/usr/bin/gnome-terminal"})
        if (QFileInfo(program).isExecutable()) return program;
    return {};
}
bool DeviceDiagnostics::cameraSupportReady() const { return m_cameraReady; }
bool DeviceDiagnostics::micSupportReady() const
{
    return !QStandardPaths::findExecutable("parec").isEmpty()
        || !QStandardPaths::findExecutable("arecord").isEmpty();
}
bool DeviceDiagnostics::cheeseReady() const
{
    return !QStandardPaths::findExecutable("cheese").isEmpty();
}
bool DeviceDiagnostics::pavucontrolReady() const
{
    return !QStandardPaths::findExecutable("pavucontrol").isEmpty();
}
bool DeviceDiagnostics::launchTool(const QString &program, const QString &label)
{
    if (m_installing) return false;
    const auto executable = QStandardPaths::findExecutable(program);
    if (executable.isEmpty()) {
        m_toolStatus = label + " is not installed. Review installation below, then rescan.";
        emit supportChanged();
        return false;
    }
    QProcess tool;
    tool.setProgram(executable);
    tool.setProcessEnvironment(utilityEnvironment());
    if (!tool.startDetached()) {
        m_toolStatus = "Could not open " + label + ": " + tool.errorString();
        qWarning().noquote() << "[Devices][Tools]" << m_toolStatus;
        emit supportChanged();
        return false;
    }
    m_toolStatus = label + " launched. It opens in a separate desktop window.";
    qInfo().noquote() << "[Devices][Tools]" << m_toolStatus;
    emit supportChanged();
    return true;
}
bool DeviceDiagnostics::openCameraTest()
{
    if (m_meetingActive) {
        m_toolStatus = "Leave the meeting before opening Cheese to avoid sharing the camera between applications.";
        emit supportChanged();
        return false;
    }
    return launchTool("cheese", "Cheese");
}
bool DeviceDiagnostics::openAudioSettings()
{
    // Volume Control must remain available to select inputs during a test call.
    return launchTool("pavucontrol", "PulseAudio Volume Control");
}
void DeviceDiagnostics::setMeetingActive(bool active)
{
    if (active == m_meetingActive) return;
    m_meetingActive = active;
    if (active) stopMicTest();
    emit meetingActiveChanged();
    emit supportChanged();
}
void DeviceDiagnostics::refreshSupport()
{
    if (m_checking || m_installing || m_probe.state() != QProcess::NotRunning) return;
    m_checking = true;
    ++m_probeGeneration;
    m_supportStatus = "Checking installed camera and microphone support…";
    m_driverStatus = QDir("/sys/class/video4linux").entryList(QDir::Dirs | QDir::NoDotAndDotDot).isEmpty()
        ? "No camera kernel device detected. USB/CSI cameras may need the board vendor's driver."
        : "Camera kernel device detected.";
    m_driverStatus += parseAlsaCapture(readFile("/proc/asound/pcm")).isEmpty()
        ? " No audio capture kernel device detected." : " Audio capture kernel device detected.";
    emit supportChanged();
    m_probePhase = 1;
    QStringList arguments{"-W", "-f=${Package}\t${db:Status-Status}\n"};
    arguments.append(requiredPackages());
    arguments.append({"qml6-module-qtmultimedia", "gstreamer1.0-plugins-base", "gstreamer1.0-plugins-good"});
    m_probe.start("/usr/bin/dpkg-query", arguments);
    // Never block the GUI when PulseAudio/package queries fail to respond.
    const auto generation = m_probeGeneration;
    QTimer::singleShot(5000, this, [this, generation] {
        if (m_checking && m_probePhase == 1 && m_probeGeneration == generation && m_probe.state() != QProcess::NotRunning) m_probe.kill();
    });
}
void DeviceDiagnostics::refreshMicrophones()
{
    m_probePhase = 2;
    if (QStandardPaths::findExecutable("pactl").isEmpty()) {
        m_microphones = parseAlsaCapture(readFile("/proc/asound/pcm"));
        finishProbe();
        return;
    }
    m_probe.start(QStandardPaths::findExecutable("pactl"), {"list", "short", "sources"});
    const auto generation = m_probeGeneration;
    QTimer::singleShot(3000, this, [this, generation] {
        if (m_checking && m_probePhase == 2 && m_probeGeneration == generation && m_probe.state() != QProcess::NotRunning) m_probe.kill();
    });
}
void DeviceDiagnostics::finishProbe()
{
    m_checking = false;
    m_supportStatus = m_missing.isEmpty() ? "Cheese, PulseAudio Volume Control and local diagnostic utilities are installed."
        : "Missing support packages: " + m_missing.join(", ");
    if (!QFile::exists("/usr/bin/apt-get"))
        m_supportStatus += " Automatic installation is supported on Ubuntu/Debian with apt.";
    else if (!QFile::exists("/usr/bin/sudo"))
        m_supportStatus += " A system administrator must install/configure sudo first.";
    else if (terminalProgram().isEmpty())
        m_supportStatus += " Install Xfce Terminal or GNOME Terminal to use the sudo installer.";
    emit supportChanged();
    emit microphonesChanged();
    qInfo().noquote() << "[Devices][Check]" << m_supportStatus << m_driverStatus;
    if (!m_missing.isEmpty() && !m_prompted && !m_meetingActive) {
        m_prompted = true;
        emit installSuggested();
    }
}
void DeviceDiagnostics::installSupport()
{
    // Only called after the application's explicit Yes/Install dialog.
    if (!canInstall()) return;
    stopMicTest();
    QTemporaryDir directory(QDir::tempPath() + "/openroom-support-XXXXXX");
    const QString scriptPath = directory.path() + "/install.sh";
    QFile script(scriptPath);
    const auto content = installerScript(m_missing);
    if (!directory.isValid() || content.isEmpty() || !script.open(QIODevice::WriteOnly)
        || script.write(content) != content.size()) {
        m_supportStatus = "Could not prepare the private terminal installer. Check free disk space and temporary-directory permissions.";
        emit supportChanged();
        return;
    }
    script.close();
    script.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
    QProcess terminal;
    terminal.setProgram(terminalProgram());
    terminal.setArguments(terminalArguments(terminal.program(), scriptPath, directory.path()));
    auto environment = utilityEnvironment();
    environment.remove("BASH_ENV");
    environment.remove("ENV");
    environment.insert("PATH", "/usr/sbin:/usr/bin:/sbin:/bin");
    terminal.setProcessEnvironment(environment);
    terminal.setWorkingDirectory(directory.path());
    terminal.setStandardOutputFile(directory.path() + "/terminal-output.log");
    terminal.setStandardErrorFile(directory.path() + "/terminal-error.log");
    if (!terminal.startDetached(&m_installPid)) {
        m_supportStatus = "Could not open the installation terminal: " + terminal.errorString();
        qWarning().noquote() << "[Devices][Install]" << m_supportStatus;
        emit supportChanged();
        return;
    }
    directory.setAutoRemove(false); // Installation is independent of app lifetime.
    m_installDirectory = directory.path();
    m_installLogOffset = 0;
    m_installLogTail.clear();
    m_lastInstallError.clear();
    m_installPolls = 0;
    m_installing = true;
    m_prompted = true;
    m_supportStatus = "Installation terminal opened. Enter your Ubuntu password at the sudo prompt; follow progress there or in Backend logs.";
    qInfo().noquote() << "[Devices][Install] User approved sudo installation in" << terminal.program()
                      << "(password entered only in terminal). Log directory:" << m_installDirectory;
    emit supportChanged();
    m_installPoll.start(500);
}
void DeviceDiagnostics::pollInstaller()
{
    if (!m_installing) return;
    QFile output(m_installDirectory + "/output.log");
    if (output.open(QIODevice::ReadOnly) && output.seek(m_installLogOffset)) {
        m_installLogTail += output.read(64 * 1024);
        m_installLogOffset = output.pos();
        qsizetype newline;
        while ((newline = m_installLogTail.indexOf('\n')) >= 0) {
            const auto line = m_installLogTail.left(newline);
            const auto trimmed = line.trimmed();
            if (trimmed.startsWith("E:") || trimmed.startsWith("Err:") || trimmed.startsWith("dpkg:")
                || trimmed.startsWith("sudo:"))
                m_lastInstallError = QString::fromUtf8(trimmed).left(1024);
            if (!line.trimmed().isEmpty())
                qInfo().noquote() << "[Devices][Install]" << QString::fromUtf8(line).left(4096);
            m_installLogTail.remove(0, newline + 1);
        }
        if (m_installLogTail.size() > 4096) m_installLogTail = m_installLogTail.right(4096);
        if (!output.atEnd()) return; // Drain log before reporting completion.
    }
    const auto result = readFile(m_installDirectory + "/result").trimmed();
    bool valid = false;
    const int code = result.toInt(&valid);
    if (valid && code >= 0 && code <= 255) {
        installFinished(code);
        return;
    }
#ifdef Q_OS_LINUX
    if (++m_installPolls > 4 && !QFile::exists("/proc/" + QString::number(m_installPid))) {
        const auto error = readFile(m_installDirectory + "/terminal-error.log");
        if (!error.trimmed().isEmpty())
            qWarning().noquote() << "[Devices][Install]" << QString::fromUtf8(error).left(4096);
        installFinished(-1); // Terminal closed/failed; not a successful install.
    }
#endif
}
void DeviceDiagnostics::installFinished(int code)
{
    m_installPoll.stop();
    m_installing = false;
    if (code == 0) {
        qInfo() << "[Devices][Install] Support installation completed; rescanning.";
        refreshSupport();
    } else {
        m_supportStatus = code < 0 ? "Installation terminal closed before completion or could not open."
            : "Installation failed or was cancelled (code " + QString::number(code) + ").";
        if (!m_lastInstallError.isEmpty()) m_supportStatus += " " + m_lastInstallError;
        m_supportStatus += " See the terminal or Backend logs; you can retry from Settings. No kernel/BSP changes were requested.";
        qWarning().noquote() << "[Devices][Install]" << m_supportStatus;
        emit supportChanged();
    }
}
void DeviceDiagnostics::startMicTest(int index)
{
    if (m_meetingActive || m_installing || m_capture.state() != QProcess::NotRunning) return;
    if (index < 0 || index >= m_microphones.size()) {
        m_micStatus = "No microphone selected. Connect a microphone and rescan.";
        emit micChanged(); return;
    }
    const auto device = m_microphones[index].toMap();
    const auto backend = device["backend"].toString();
    const auto program = QStandardPaths::findExecutable(backend == "pulse" ? "parec" : "arecord");
    if (program.isEmpty()) {
        m_micStatus = "Microphone utilities are missing. Review the support installation below.";
        emit micChanged(); return;
    }
    QStringList arguments;
    if (backend == "pulse") arguments = {"--raw", "--format=s16le", "--rate=16000", "--channels=1", "--device=" + device["id"].toString()};
    else arguments = {"-q", "-D", device["id"].toString(), "-t", "raw", "-f", "S16_LE", "-r", "16000", "-c", "1"};
    m_tail.clear(); m_error.clear(); m_power = 0; m_samples = 0;
    m_level = 0; m_db = -60; m_clipping = false; m_captureRequested = true;
    m_capture.start(program, arguments); // stdout PCM is metered, never persisted or logged.
}
void DeviceDiagnostics::readMic()
{
    if (!m_micRunning) { m_capture.readAllStandardOutput(); return; }
    QByteArray pcm = m_tail + m_capture.readAllStandardOutput();
    m_tail = pcm.size() % 2 ? pcm.right(1) : QByteArray();
    pcm.truncate(pcm.size() - pcm.size() % 2);
    for (qsizetype i = 0; i < pcm.size(); i += 2) {
        const auto sample = qFromLittleEndian<qint16>(reinterpret_cast<const uchar *>(pcm.constData() + i));
        m_power += double(sample) * sample;
        ++m_samples;
        m_clipping |= std::abs(int(sample)) >= 32700;
    }
    if (!pcm.isEmpty()) {
        m_noData.start(5000);
    }
}
void DeviceDiagnostics::stopMicTest()
{
    m_meter.stop(); m_testLimit.stop(); m_noData.stop();
    m_captureRequested = false;
    m_micRunning = false; m_level = 0; m_db = -60; m_clipping = false;
    m_micStatus = "Microphone test stopped. No audio was saved.";
    if (m_capture.state() != QProcess::NotRunning) {
        const auto pid = m_capture.processId();
        m_capture.terminate();
        QTimer::singleShot(1000, this, [this, pid] {
            if (pid > 0 && m_capture.processId() == pid && m_capture.state() != QProcess::NotRunning) m_capture.kill();
        });
    }
    emit micChanged();
}
