#include <QAction>
#include <QApplication>
#include <QFile>
#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMainWindow>
#include <QMessageBox>
#include <QRegularExpression>
#include <QStatusBar>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QToolBar>
#include <QWebEngineDownloadRequest>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineSettings>
#include <QWebEngineView>
#include <cstdio>
#include <memory>

namespace {

class GalleryPage final : public QWebEnginePage
{
public:
    GalleryPage(QWebEngineProfile *profile, QObject *parent, const QUrl &origin)
        : QWebEnginePage(profile, parent), m_origin(origin) {}

    bool localPage(const QUrl &url) const
    {
        return url.scheme() == m_origin.scheme() && url.host() == m_origin.host()
            && url.port() == m_origin.port() && url.userInfo().isEmpty() && !url.hasQuery()
            && (url.path() == "/" || url.path() == "/ended");
    }

protected:
    bool acceptNavigationRequest(const QUrl &url, NavigationType, bool mainFrame) override
    {
        if (localPage(url)) return true;
        if (mainFrame) return false;
        if (url == QUrl(QStringLiteral("about:blank"))) return true;
        const auto host = url.host();
        return url.scheme() == "https" && url.userInfo().isEmpty()
            && (host == "zoom.us" || host.endsWith(".zoom.us")
                || host == "zoom.com" || host.endsWith(".zoom.com"));
    }

    void javaScriptConsoleMessage(JavaScriptConsoleMessageLevel, const QString &, int, const QString &) override
    {
        // Meeting details stay in the viewer.
    }

private:
    QUrl m_origin;
};

void serveGallery(QTcpServer &server)
{
    QObject::connect(&server, &QTcpServer::newConnection, &server, [&server]() {
        while (auto *socket = server.nextPendingConnection()) {
            QObject::connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            QTimer::singleShot(5000, socket, [socket]() { socket->abort(); });
            const auto request = std::make_shared<QByteArray>();
            QObject::connect(socket, &QTcpSocket::readyRead, socket, [socket, request]() {
                if (socket->property("handled").toBool()) return;
                *request += socket->readAll();
                if (request->size() > 16384) { socket->abort(); return; }
                if (!request->contains("\r\n\r\n")) return;
                socket->setProperty("handled", true);

                const auto line = request->left(request->indexOf("\r\n")).split(' ');
                const auto path = line.value(0) == "GET" ? line.value(1) : QByteArray();
                const bool script = path == "/gallery.js";
                QFile resource(script ? ":/web-gallery/gallery.js" : ":/web-gallery/gallery.html");
                QByteArray body;
                int code = 404;
                if (path == "/" || script) {
                    code = resource.open(QIODevice::ReadOnly) ? 200 : 500;
                    if (code == 200) body = resource.readAll();
                } else if (path == "/ended") {
                    code = 200;
                    body = "<!doctype html><title>Meeting ended</title><h1>Meeting ended</h1>"
                           "<p>Select Return to Bigbuddi to close this window.</p>";
                }
                if (body.isEmpty()) body = code == 404 ? "Not found" : "Unable to load the viewer";
                socket->write("HTTP/1.1 " + QByteArray::number(code) + (code == 200 ? " OK\r\n" : " Error\r\n")
                    + "Content-Type: " + QByteArray(script ? "text/javascript" : "text/html") + "; charset=utf-8\r\n"
                    + "Content-Length: " + QByteArray::number(body.size())
                    + "\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nConnection: close\r\n\r\n" + body);
                socket->disconnectFromHost();
            });
        }
    });
}

} // namespace

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Bigbuddi Web Gallery"));
    QByteArray input;
    for (int ch; input.size() < 16384 && (ch = std::getchar()) != EOF && ch != '\n'; )
        input.append(static_cast<char>(ch));
    const auto session = QJsonDocument::fromJson(input).object();
    input.fill('\0');
    if (!QRegularExpression(QStringLiteral("^\\d{9,11}$")).match(session.value("meetingNumber").toString()).hasMatch()
        || session.value("signature").toString().split('.').size() != 3) {
        return 2;
    }

    QTcpServer server;
    if (!server.listen(QHostAddress::LocalHost, 0)) return 3;
    serveGallery(server);
    const QUrl local(QStringLiteral("http://127.0.0.1:%1/").arg(server.serverPort()));

    QWebEngineProfile profile;
    QMainWindow window;
    auto *view = new QWebEngineView(&window);
    auto *page = new GalleryPage(&profile, view, local);
    view->setPage(page);
    view->setContextMenuPolicy(Qt::NoContextMenu);
    for (const auto setting : {QWebEngineSettings::JavascriptCanAccessClipboard,
                               QWebEngineSettings::LocalContentCanAccessFileUrls,
                               QWebEngineSettings::LocalContentCanAccessRemoteUrls}) {
        page->settings()->setAttribute(setting, false);
    }
    window.setWindowTitle(QStringLiteral("Bigbuddi — Web Meeting Gallery"));
    window.resize(1100, 740);
    window.setCentralWidget(view);
    auto *toolbar = window.addToolBar(QStringLiteral("Bigbuddi"));
    toolbar->setMovable(false);
    QObject::connect(toolbar->addAction(QStringLiteral("Return to Bigbuddi")), &QAction::triggered,
                     &window, &QMainWindow::close);
    QObject::connect(page, &QWebEnginePage::windowCloseRequested, &window, &QMainWindow::close);
    QObject::connect(&profile, &QWebEngineProfile::downloadRequested, &window,
                     [](QWebEngineDownloadRequest *download) { download->cancel(); });
    QObject::connect(page, &QWebEnginePage::featurePermissionRequested, &window,
                     [page, local, &window](const QUrl &origin, QWebEnginePage::Feature feature) {
        const bool ownOrigin = origin.scheme() == local.scheme() && origin.host() == local.host()
            && origin.port() == local.port();
        const bool camera = feature == QWebEnginePage::MediaVideoCapture
            || feature == QWebEnginePage::MediaAudioVideoCapture;
        const bool microphone = feature == QWebEnginePage::MediaAudioCapture
            || feature == QWebEnginePage::MediaAudioVideoCapture;
        bool allowed = false;
        if (ownOrigin && (camera || microphone)) {
            const auto device = camera && microphone ? QStringLiteral("camera and microphone")
                              : camera ? QStringLiteral("camera") : QStringLiteral("microphone");
            allowed = QMessageBox::question(&window, QStringLiteral("Zoom device access"),
                QStringLiteral("Allow this meeting to use the %1?").arg(device),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes;
        }
        page->setFeaturePermission(origin, feature, allowed ? QWebEnginePage::PermissionGrantedByUser
                                                            : QWebEnginePage::PermissionDeniedByUser);
    });
    QObject::connect(view, &QWebEngineView::loadFinished, &window, [view, local, &session, &window](bool loaded) {
        if (!loaded) {
            window.statusBar()->showMessage(QStringLiteral("Could not load the Web Meeting SDK viewer."));
            return;
        }
        if (view->url() == local) {
            auto json = QJsonDocument(session).toJson(QJsonDocument::Compact);
            view->page()->runJavaScript(QStringLiteral("window.configureMeetingGallery(%1)").arg(QString::fromUtf8(json)));
            json.fill('\0');
        }
    });
    view->setUrl(local);
    window.show();
    return app.exec();
}
