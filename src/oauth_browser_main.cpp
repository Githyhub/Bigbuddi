#include "OAuthBrowserWindow.h"
#include <QApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QWebEngineProfile>
#include <cstdio>
#include <iostream>
#include <string>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("openroom_oauth_browser"));
    app.setApplicationDisplayName(QStringLiteral("Bigbuddi Zoom sign-in"));
    // The helper is app-owned. URLs are received privately over the parent's pipe.
    QByteArray input;
    for (int ch; input.size() < 16384 && (ch = std::getchar()) != EOF && ch != '\n'; )
        input.append(static_cast<char>(ch));
    const auto object = QJsonDocument::fromJson(input).object();
    OAuthNavigationPolicy policy;
    if (!policy.configure(QUrl(object.value("authorization_url").toString()))) {
        std::fputs("Invalid Zoom PKCE authorization request.\n", stderr);
        return 2;
    }
    QWebEngineProfile profile; // Off-the-record: no persistent login cookies/cache.
    OAuthBrowserWindow window(&profile, policy);
    window.show();
    window.start();
    app.exec();
    return window.callbackCompleted() ? 0 : 1;
}
