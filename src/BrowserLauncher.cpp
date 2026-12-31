#include "BrowserLauncher.h"
#include "OAuthNavigationPolicy.h"
#include "EmbeddedBrowserEnvironment.h"
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QPointer>
#include <QProcess>
#include <QProcessEnvironment>
#include <QStandardPaths>
#ifdef USE_WEB_MEETING_GALLERY
#include <QJsonDocument>
#include <QJsonObject>
#endif

BrowserLauncher::~BrowserLauncher()
{
    closeAuthorization();
#ifdef USE_WEB_MEETING_GALLERY
    closeWebMeeting();
#endif
}

BrowserLauncher *BrowserLauncher::instance()
{
    static QPointer<BrowserLauncher> controller;
    if (!controller) controller = new BrowserLauncher(QCoreApplication::instance());
    return controller;
}

void BrowserLauncher::closeAuthorization()
{
    // Firefox/default-browser windows belong to the user, not this application.
    // The backend still closes its loopback listener and clears pending PKCE state.
}

bool BrowserLauncher::launch(const QUrl &url)
{
    if (url.path() == QStringLiteral("/oauth/authorize")) {
        OAuthNavigationPolicy policy;
        if (!policy.configure(url)) return false;
    }
    if (!url.isValid() || (url.scheme() != "https" && url.scheme() != "http"))
        return false;
#ifdef Q_OS_LINUX
    QString program = QDir::homePath() + "/.local/share/openroom/browser/current/firefox";
    if (!QFileInfo(program).isExecutable()) {
        program.clear();
        for (const auto *candidate : {"xdg-open", "firefox", "firefox-esr", "chromium", "chromium-browser"}) {
            program = QStandardPaths::findExecutable(QString::fromLatin1(candidate));
            if (!program.isEmpty()) break;
        }
    }
    if (program.isEmpty()) return false;
    QProcess browser;
    browser.setProcessEnvironment(EmbeddedBrowserEnvironment::clean());
    browser.setProgram(program);
    browser.setArguments({url.toString(QUrl::FullyEncoded)});
    browser.setWorkingDirectory(QDir::homePath());
    browser.setStandardOutputFile(QProcess::nullDevice());
    browser.setStandardErrorFile(QProcess::nullDevice());
    return browser.startDetached();
#else
    return QDesktopServices::openUrl(url);
#endif
}

#ifdef USE_WEB_MEETING_GALLERY
bool BrowserLauncher::openWebMeeting(const QJsonObject &session)
{
    if (m_webMeeting) return false;

    const auto executable = QCoreApplication::applicationDirPath() + QStringLiteral("/openroom_web_gallery");
    if (!QFileInfo(executable).isExecutable()) return false;

    auto *process = new QProcess(this);
    process->setProgram(executable);
    process->setProcessEnvironment(EmbeddedBrowserEnvironment::authorization());
    process->setStandardOutputFile(QProcess::nullDevice());
    process->setStandardErrorFile(QProcess::nullDevice());
    process->start();
    if (!process->waitForStarted(3000)) {
        process->deleteLater();
        return false;
    }

    m_webMeeting = process;
    connect(process, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this, [this, process]() {
        if (m_webMeeting == process) m_webMeeting.clear();
        process->deleteLater();
    });
    auto request = QJsonDocument(session).toJson(QJsonDocument::Compact);
    request += '\n';
    const bool written = request.size() <= 16384 && process->write(request) == request.size();
    request.fill('\0');
    process->closeWriteChannel();
    if (!written) closeWebMeeting();
    return written;
}

void BrowserLauncher::closeWebMeeting()
{
    if (!m_webMeeting) return;
    auto *process = m_webMeeting.data();
    m_webMeeting.clear();
    disconnect(process, nullptr, this, nullptr);
    if (process->state() != QProcess::NotRunning) {
        process->terminate();
        if (!process->waitForFinished(1000)) {
            process->kill();
            process->waitForFinished(1000);
        }
    }
    process->deleteLater();
}
#endif
