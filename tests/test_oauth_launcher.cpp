#include "../src/BrowserLauncher.h"
#include "../src/OAuthNavigationPolicy.h"
#include "../src/PublicOAuthConfig.h"
#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrlQuery>
#include <cstdio>
#include <cstdlib>

static void check(bool ok, const char *message) {
    if (!ok) { std::fprintf(stderr, "FAIL: %s\n", message); std::exit(1); }
}
static void settle() {
    QEventLoop loop; QTimer::singleShot(200, &loop, &QEventLoop::quit); loop.exec();
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir temporary;
    check(temporary.isValid(), "temporary directory");
    QSettings settings(temporary.filePath("settings.ini"), QSettings::IniFormat);
    check(PublicOAuthConfig::defaultClientId() == "3U2ZO5XnSaOA13AJ4lVm1g", "requested public client ID included in build");
    check(PublicOAuthConfig::clientId(settings) == PublicOAuthConfig::defaultClientId(), "public ID ready on first launch");
    check(!PublicOAuthConfig::mayLoadRefreshToken(settings, PublicOAuthConfig::clientId(settings)), "bundled ID cannot adopt an unbound old token");
    settings.setValue("oauth/refreshTokenClientId", PublicOAuthConfig::defaultClientId());
    check(PublicOAuthConfig::mayLoadRefreshToken(settings, PublicOAuthConfig::clientId(settings)), "token bound to bundled client can be reused");
    settings.setValue("oauth/clientId", "user-override");
    check(PublicOAuthConfig::clientId(settings) == "user-override", "saved ID takes precedence");
    check(!PublicOAuthConfig::mayLoadRefreshToken(settings, "user-override"), "token from other client rejected");
    settings.remove("oauth/clientId"); settings.setValue("oauth/defaultClientDisabled", true);
    check(PublicOAuthConfig::clientId(settings).isEmpty(), "explicit removal stays removed across restarts");

    QUrl url("https://zoom.us/oauth/authorize");
    QUrlQuery query;
    query.addQueryItem("client_id", "public-fixture"); query.addQueryItem("response_type", "code");
    query.addQueryItem("redirect_uri", "http://127.0.0.1:38291/callback");
    query.addQueryItem("state", "private-state-fixture"); query.addQueryItem("code_challenge", "test-challenge");
    query.addQueryItem("code_challenge_method", "S256"); url.setQuery(query);
    OAuthNavigationPolicy policy;
    check(policy.configure(url), "valid Zoom PKCE URL");
    check(policy.allows(QUrl("https://enterprise.example/signin")), "HTTPS SSO redirect allowed");
    const QUrl callback("http://127.0.0.1:38291/callback?code=fixture&state=private-state-fixture");
    check(policy.isCallback(callback) && policy.allows(callback), "exact state-bound loopback callback allowed");
    for (const auto *bad : {"file:///etc/passwd", "javascript:alert(1)", "http://enterprise.example/",
         "http://127.0.0.1:38292/callback?state=private-state-fixture&code=fixture",
         "http://127.0.0.1:38291/callback?state=wrong&code=fixture",
         "http://127.0.0.1:38291/callback?state=private-state-fixture&state=wrong&code=fixture"})
        check(!policy.allows(QUrl(bad)), "unsafe sign-in navigation blocked");
    check(!OAuthNavigationPolicy::isZoomAuthorizationUrl(QUrl("https://zoom.us.evil.example/oauth/authorize")), "lookalike Zoom origin rejected");
    check(!policy.configure(QUrl("https://zoom.us/oauth/authorize")), "missing PKCE parameters rejected");

#ifdef Q_OS_LINUX
    qputenv("HOME", temporary.path().toUtf8());
    const auto directory = temporary.filePath(".local/share/openroom/browser/current");
    check(QDir().mkpath(directory), "browser fixture directory");
    const auto browserPath = directory + "/firefox";
    qputenv("OPENROOM_TEST_OUTPUT", temporary.path().toUtf8());
    const QByteArray fixture = "#!/bin/sh\nprintf '%s' \"$1\" > \"$OPENROOM_TEST_OUTPUT/url\"\n/usr/bin/env > \"$OPENROOM_TEST_OUTPUT/environment\"\n/usr/bin/touch \"$OPENROOM_TEST_OUTPUT/done\"\n";
    auto createBrowser = [&](const QString &path) {
        QFile browser(path);
        check(browser.open(QIODevice::WriteOnly), "create browser fixture");
        browser.write(fixture); browser.close();
        check(browser.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner), "browser is executable");
    };
    createBrowser(browserPath);
    qputenv("OPENROOM_OAUTH_BROWSER_HELPER", temporary.filePath("must-not-launch-html-helper").toUtf8());
    qputenv("LD_LIBRARY_PATH", "/sdk/private"); qputenv("QT_PLUGIN_PATH", "/sdk/plugins");
    qputenv("OPENROOM_MEETING_SDK_JWT", "test-secret"); qputenv("QTWEBENGINE_REMOTE_DEBUGGING", "9222");
    qputenv("DISPLAY", ":77"); qputenv("DBUS_SESSION_BUS_ADDRESS", "unix:path=/test/session");
    bool cancelled = false;
    QObject::connect(BrowserLauncher::instance(), &BrowserLauncher::authorizationCancelled, &app, [&]() { cancelled = true; });
    auto waitForBrowser = [&]() {
        for (int i = 0; i < 15 && !QFile::exists(temporary.filePath("done")); ++i) settle();
        check(QFile::exists(temporary.filePath("done")), "external browser ran");
    };
    check(BrowserLauncher::launch(url), "OAuth opens bundled Firefox, ignoring the HTML helper");
    waitForBrowser();
    QFile actualUrl(temporary.filePath("url")), environment(temporary.filePath("environment"));
    check(actualUrl.open(QIODevice::ReadOnly) && environment.open(QIODevice::ReadOnly), "browser output captured");
    check(actualUrl.readAll() == url.toEncoded(), "complete PKCE URL including state reaches Firefox");
    const auto values = environment.readAll();
    for (const auto *name : {"/sdk/private", "QT_PLUGIN_PATH=", "OPENROOM_MEETING_SDK_JWT=", "QTWEBENGINE_REMOTE_DEBUGGING="})
        check(!values.contains(name), "browser environment excludes SDK libraries, tokens, and remote debugging");
    check(values.contains("DISPLAY=:77\n") && values.contains("DBUS_SESSION_BUS_ADDRESS=unix:path=/test/session\n"), "desktop session retained");
    BrowserLauncher::instance()->closeAuthorization(); settle();
    check(!cancelled, "closing authorization state does not close or cancel the external browser");
    actualUrl.close(); environment.close();
    check(QFile::remove(browserPath), "remove bundled-browser fixture");
    check(QFile::remove(temporary.filePath("done")), "reset completion marker");
    const auto bin = temporary.filePath("bin");
    check(QDir().mkpath(bin), "default browser fixture directory");
    createBrowser(bin + "/xdg-open");
    qputenv("PATH", bin.toUtf8());
    check(BrowserLauncher::launch(url), "missing bundled Firefox uses the system default browser");
    waitForBrowser();
    check(QFile::remove(bin + "/xdg-open"), "remove default-browser fixture");
    check(!BrowserLauncher::launch(url), "missing browsers fail cleanly without using HTML helper");
    check(!BrowserLauncher::launch(QUrl("file:///etc/passwd")), "local file URL rejected");
    check(!BrowserLauncher::launch(QUrl("https://zoom.us/oauth/authorize")), "incomplete OAuth request rejected before opening browser");
#endif
    std::puts("PASS: Firefox/default OAuth launcher, complete PKCE URL, clean environment, and public ID binding");
}
