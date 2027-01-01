#include "EmbeddedBrowserEnvironment.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#ifdef Q_OS_LINUX
#include <unistd.h>
#endif

QProcessEnvironment EmbeddedBrowserEnvironment::clean()
{
    auto environment = QProcessEnvironment::systemEnvironment();
    for (const auto *name : {"LD_LIBRARY_PATH", "LD_PRELOAD", "QT_PLUGIN_PATH",
                            "QT_QPA_PLATFORM_PLUGIN_PATH", "QML_IMPORT_PATH", "QML2_IMPORT_PATH",
                            "OPENROOM_MEETING_SDK_JWT", "BASH_ENV", "ENV",
                            "QTWEBENGINE_REMOTE_DEBUGGING", "OPENROOM_OAUTH_BROWSER_HELPER",
                            "QTWEBENGINEPROCESS_PATH", "QTWEBENGINE_RESOURCES_PATH", "QTWEBENGINE_LOCALES_PATH"})
        environment.remove(QString::fromLatin1(name));
    return environment;
}

QProcessEnvironment EmbeddedBrowserEnvironment::authorization()
{
    auto environment = clean();
#ifdef Q_OS_LINUX
    if (!QFileInfo::exists(QStringLiteral("/etc/nv_tegra_release"))) return environment;
    const auto readelf = QStandardPaths::findExecutable(QStringLiteral("readelf"));
    if (readelf.isEmpty()) return environment;
    // R32 Jetsons may redirect libdrm.so.2 to NVDC, which cannot load Mesa.
    // Isolate only the distro's public libdrm; never carry SDK library paths forward.
    QDir libraries(QStringLiteral("/usr/lib/aarch64-linux-gnu"));
    for (const auto &name : libraries.entryList({QStringLiteral("libdrm.so.2.*")}, QDir::Files, QDir::Name)) {
        const auto candidate = libraries.absoluteFilePath(name);
        QProcess probe;
        probe.setProcessEnvironment(environment);
        probe.start(readelf, {"--wide", "--dyn-syms", candidate});
        if (!probe.waitForFinished(2000)) { probe.kill(); probe.waitForFinished(); continue; }
        if (probe.exitCode() != 0 || !probe.readAllStandardOutput().contains("drmCloseBufferHandle")) continue;
        QString runtime = environment.value(QStringLiteral("XDG_RUNTIME_DIR"));
        if (runtime.isEmpty()) runtime = QDir::tempPath() + QStringLiteral("/openroom-oauth-%1").arg(getuid());
        const auto directory = runtime + QStringLiteral("/openroom-oauth-compat-lib");
        if (!QDir().mkpath(directory)) return environment;
        const QFileInfo info(directory);
        if (info.isSymLink() || info.ownerId() != getuid()) return environment;
        QFile::setPermissions(directory, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        const auto link = directory + QStringLiteral("/libdrm.so.2");
        if (!QFileInfo::exists(link) && !QFileInfo(link).isSymLink()) QFile::link(candidate, link);
        if (QFileInfo(link).canonicalFilePath() == QFileInfo(candidate).canonicalFilePath())
            environment.insert(QStringLiteral("LD_LIBRARY_PATH"), directory);
        return environment;
    }
#endif
    return environment;
}
