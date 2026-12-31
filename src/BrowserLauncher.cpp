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

BrowserLauncher::~BrowserLauncher() { closeAuthorization(); }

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
