#include <QGuiApplication>
#include <QIcon>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickView>
#include <QQuickItem>
#include <QScreen>
#include <QDebug>
#include <QCommandLineParser>
#include <QCommandLineOption>
#include <QMutex>
#include <QMutexLocker>
#include <QTextStream>
#include <QTimer>
#include <cstdio>
#include <cstdlib>
#include "RoomEngine.h"
#include "MeetingVideoProvider.h"
#include "BackendConsole.h"
#include "DeviceDiagnostics.h"
#include "BrowserLauncher.h"

namespace {

QFile g_logFile;
QMutex g_logMutex;

const char *messageLevel(QtMsgType type)
{
    switch (type) {
    case QtDebugMsg: return "DEBUG";
    case QtInfoMsg: return "INFO";
    case QtWarningMsg: return "WARN";
    case QtCriticalMsg: return "ERROR";
    case QtFatalMsg: return "FATAL";
    }
    return "LOG";
}

void openRoomMessageHandler(QtMsgType type, const QMessageLogContext &, const QString &message)
{
    const QString line = QStringLiteral("%1 [%2] %3")
        .arg(QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs),
             QString::fromLatin1(messageLevel(type)),
             message);
    const QByteArray utf8Line = line.toUtf8();

    std::fprintf(stderr, "%s\n", utf8Line.constData());
    std::fflush(stderr);

    {
        QMutexLocker locker(&g_logMutex);
        if (g_logFile.isOpen()) {
            QTextStream stream(&g_logFile);
            stream << line << Qt::endl;
        }
    }

    if (type == QtFatalMsg) {
        std::abort();
    }
}

QString initializeLogging()
{
    QString stateRoot = qEnvironmentVariable("XDG_STATE_HOME");
    if (stateRoot.isEmpty()) {
        stateRoot = QDir::homePath() + QStringLiteral("/.local/state");
    }
    const QString logDirectory = qEnvironmentVariable(
        "OPENROOM_LOG_DIR", stateRoot + QStringLiteral("/openroom"));
    if (!QDir().mkpath(logDirectory)) {
        return {};
    }

    const QString logPath = logDirectory + QStringLiteral("/openroom.log");
    if (QFileInfo(logPath).size() > 5 * 1024 * 1024) {
        const QString previousLog = logPath + QStringLiteral(".1");
        QFile::remove(previousLog);
        QFile::rename(logPath, previousLog);
    }
    g_logFile.setFileName(logPath);
    if (!g_logFile.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        return {};
    }
    return logPath;
}

} // namespace

int main(int argc, char *argv[])
{
    // Force software OpenGL or standard OpenGL for Linux / WSLg / ARM compatibility
    qputenv("QT_QUICK_CONTROLS_STYLE", "Basic");

    QGuiApplication app(argc, argv);
    BrowserLauncher &browserLauncher = *BrowserLauncher::instance();
    app.setApplicationName("Bigbuddi");
    app.setApplicationDisplayName("Bigbuddi");
    app.setDesktopFileName("bigbuddi");
    app.setWindowIcon(QIcon(QStringLiteral(":/bigbuddi.png")));
    app.setApplicationVersion("1.0.0");
    app.setOrganizationName("ZoomLab");

    const QString logPath = initializeLogging();
    qInstallMessageHandler(openRoomMessageHandler);
    if (logPath.isEmpty()) {
        qWarning() << "[Bigbuddi] Persistent log file could not be opened; continuing with terminal logging only.";
    } else {
        qInfo().noquote() << "[Bigbuddi] Persistent log:" << logPath;
    }

    QCommandLineParser parser;
    parser.setApplicationDescription("Bigbuddi Native Linux / ARM Single-Display Meeting Appliance");
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption kioskOption(QStringList() << "k" << "kiosk", "Launch in full-screen appliance kiosk mode");
    parser.addOption(kioskOption);

    QCommandLineOption splitOption(QStringList() << "s" << "split", "Legacy desktop option (single main window)");
    parser.addOption(splitOption);

    parser.process(app);

    bool isKiosk = parser.isSet(kioskOption);

    const QString consoleDirectory = logPath.isEmpty()
        ? QDir::tempPath() + QStringLiteral("/openroom-console") : QFileInfo(logPath).absolutePath();
    BackendConsole backendConsole(consoleDirectory + QStringLiteral("/backend-console.log"));
    QQuickView consoleView;
    consoleView.setTitle(QStringLiteral("Bigbuddi - Backend Console"));
    consoleView.setResizeMode(QQuickView::SizeRootObjectToView);
    consoleView.rootContext()->setContextProperty("backendConsole", &backendConsole);
    consoleView.setSource(QUrl(QStringLiteral("qrc:/BackendConsole.qml")));
    consoleView.resize(960, 600);
    QObject::connect(&backendConsole, &BackendConsole::showRequested, &consoleView, [&consoleView]() {
        consoleView.showNormal();
        consoleView.raise();
        consoleView.requestActivate();
    });
    qInfo() << "[Console] Popup ready; app and SDK stdout/stderr capture:" << backendConsole.capturing();

    DeviceDiagnostics deviceDiagnostics;
    RoomEngine *engine = new RoomEngine(&app);
    QObject::connect(&browserLauncher, &BrowserLauncher::authorizationCancelled, engine, [engine]() {
        engine->cancelOAuthAuthorization(QStringLiteral("Zoom authorization was cancelled. You can try again."));
    });
    QObject::connect(&browserLauncher, &BrowserLauncher::authorizationFailed,
                     engine, &RoomEngine::cancelOAuthAuthorization);
    QObject::connect(engine, &RoomEngine::oauthStateChanged, &browserLauncher, [&browserLauncher, engine]() {
        if (engine->oauthVerificationUrl().isEmpty()) browserLauncher.closeAuthorization();
    });
    QObject::connect(&app, &QGuiApplication::aboutToQuit, &browserLauncher, &BrowserLauncher::closeAuthorization);
#ifdef USE_WEB_MEETING_GALLERY
    QObject::connect(&app, &QGuiApplication::aboutToQuit, &browserLauncher, &BrowserLauncher::closeWebMeeting);
#endif
    if (!engine->initialize()) {
        qCritical() << "Failed to initialize RoomEngine";
        qCritical() << "[Console] Backend initialization failed. Console remains open for diagnosis; close it to exit.";
        backendConsole.drain();
        consoleView.show();
        app.exec();
        return 1;
    }

    const QList<QScreen*> screens = QGuiApplication::screens();
    QObject::connect(engine, &RoomEngine::inMeetingChanged, &deviceDiagnostics, [&deviceDiagnostics, engine]() {
        deviceDiagnostics.setMeetingActive(engine->inMeeting());
    });
    qInfo() << "==========================================================";
    qInfo() << " Bigbuddi Native C++ / Qt 6 Appliance";
    qInfo() << " Detected Display Count:" << screens.size();
    for (int i = 0; i < screens.size(); ++i) {
        QRect geo = screens[i]->geometry();
        qInfo() << QString(" Display %1: %2x%3 at (%4, %5) Primary: %6")
                   .arg(i).arg(geo.width()).arg(geo.height()).arg(geo.x()).arg(geo.y())
                   .arg(screens[i] == QGuiApplication::primaryScreen());
    }
    qInfo() << "==========================================================";

    QScreen *primaryScreen = QGuiApplication::primaryScreen();
    // One main window owns both the keypad and the participant gallery.
    QQuickView *mainView = new QQuickView();
    mainView->setTitle("Bigbuddi - Meeting Appliance");
    auto *videoProvider = new MeetingVideoProvider();
    mainView->engine()->addImageProvider(QStringLiteral("meetingvideo"), videoProvider);
    engine->setVideoProvider(videoProvider);
    mainView->rootContext()->setContextProperty("room", engine);
    mainView->rootContext()->setContextProperty("browserLauncher", &browserLauncher);
    mainView->rootContext()->setContextProperty("backendConsole", &backendConsole);
    mainView->rootContext()->setContextProperty("deviceDiagnostics", &deviceDiagnostics);
    mainView->rootContext()->setContextProperty("windowTarget", "main");
    mainView->setResizeMode(QQuickView::SizeRootObjectToView);
    mainView->setSource(QUrl("qrc:/MainController.qml"));
    if (mainView->status() == QQuickView::Error) {
        engine->setVideoProvider(nullptr);
        delete mainView;
        return 1;
    }
    QObject::connect(&deviceDiagnostics, &DeviceDiagnostics::installSuggested, mainView, [mainView]() {
        if (!mainView->isVisible()) mainView->show();
        mainView->raise();
        mainView->requestActivate();
    });

    mainView->setScreen(primaryScreen);
    mainView->setGeometry(primaryScreen->availableGeometry());
    if (isKiosk) {
        engine->setKioskMode(true);
        mainView->showFullScreen();
    } else {
        mainView->show();
    }

    // Keep existing automation target names working with the unified window.
    QObject::connect(engine, &RoomEngine::requestWindowMinimize, [mainView](const QString &target) {
        if (target == "main" || target == "tv" || target == "monitor" || target == "both")
            mainView->showMinimized();
    });

    QObject::connect(engine, &RoomEngine::requestKioskMode, [mainView](bool enabled) {
        if (enabled) mainView->showFullScreen(); else mainView->showNormal();
    });

    QObject::connect(engine, &RoomEngine::requestWindowVisibility, [mainView](const QString &target, bool visible) {
        if (target == "main" || target == "tv" || target == "monitor" || target == "both")
            mainView->setVisible(visible);
    });

    QObject::connect(&app, &QGuiApplication::aboutToQuit, [engine, mainView]() {
        engine->setVideoProvider(nullptr);
        mainView->close();
        delete mainView;
    });

    qInfo() << "[Bigbuddi] Single main window ready; backend:" << engine->backendMode();
    QTimer::singleShot(0, &deviceDiagnostics, &DeviceDiagnostics::refreshSupport);
    const int result = app.exec();
    qInfo() << "[Bigbuddi] Event loop stopped; exit code:" << result;
    return result;
}
