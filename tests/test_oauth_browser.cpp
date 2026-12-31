#include "OAuthBrowserWindow.h"
#include <QApplication>
#include <QEventLoop>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QUrlQuery>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineView>
#include <cstdio>
#include <cstdlib>

static void check(bool ok, const char *message) {
    if (!ok) { std::fprintf(stderr, "FAIL: %s\n", message); std::exit(1); }
}
int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QTcpServer callback;
    check(callback.listen(QHostAddress::LocalHost, 0), "loopback callback server");
    const auto redirect = QString("http://127.0.0.1:%1/callback").arg(callback.serverPort());
    QUrl authorize("https://zoom.us/oauth/authorize");
    QUrlQuery query;
    query.addQueryItem("client_id", "synthetic-client"); query.addQueryItem("response_type", "code");
    query.addQueryItem("redirect_uri", redirect); query.addQueryItem("state", "synthetic-state");
    query.addQueryItem("code_challenge", "synthetic-challenge"); query.addQueryItem("code_challenge_method", "S256");
    authorize.setQuery(query);
    OAuthNavigationPolicy policy;
    check(policy.configure(authorize), "configure embedded PKCE window");
    QWebEngineProfile profile;
    check(profile.isOffTheRecord(), "sign-in profile is private");
    OAuthBrowserWindow window(&profile, policy);
    window.show();
    bool received = false, completed = false, started = false;
    QEventLoop loop;
    QObject::connect(&callback, &QTcpServer::newConnection, &app, [&]() {
        auto *socket = callback.nextPendingConnection();
        QObject::connect(socket, &QTcpSocket::readyRead, &app, [&, socket]() {
            auto data = socket->property("request").toByteArray() + socket->readAll();
            socket->setProperty("request", data);
            if (!data.contains("\r\n\r\n")) return;
            check(data.startsWith("GET /callback?code=synthetic-code&state=synthetic-state "), "WebEngine sends exact callback to existing HTTP receiver");
            received = true;
            const QByteArray body("<html><body>Authorized</body></html>");
            socket->write("HTTP/1.1 200 OK\r\nContent-Type: text/html\r\nConnection: close\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body);
            socket->disconnectFromHost();
        });
        QObject::connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
    });
    QObject::connect(&window, &OAuthBrowserWindow::callbackReceived, &app, [&]() { completed = true; loop.quit(); });
    QObject::connect(window.view()->page(), &QWebEnginePage::loadFinished, &app, [&](bool ok) {
        if (!ok || started || window.view()->url() != QUrl("about:blank")) return;
        started = true;
        window.view()->page()->runJavaScript(QStringLiteral("location.href = '%1?code=synthetic-code&state=synthetic-state'").arg(redirect));
    });
    QTimer::singleShot(15000, &loop, &QEventLoop::quit);
    // An empty local page redirects to the real loopback server; no Zoom/IdP request is made.
    window.view()->setUrl(QUrl("about:blank"));
    loop.exec();
    check(received && completed && window.callbackCompleted(), "embedded engine completes loopback authorization");
    std::puts("PASS: real Qt WebEngine, private profile, state-bound callback, and close on completion");
}
