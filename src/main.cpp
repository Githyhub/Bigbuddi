#include <QGuiApplication>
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
#include <cstdio>
#include <cstdlib>
#include "RoomEngine.h"
#include "MeetingVideoProvider.h"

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

    // Forward logs directly to RoomEngine so the live in-app debug terminal
    // can display backend events and highlight failures in real time.
    if (auto *engine = RoomEngine::instance()) {
        QMetaObject::invokeMethod(engine, "appendLog",
                                  Qt::QueuedConnection,
                                  Q_ARG(QString, QString::fromLatin1(messageLevel(type))),
                                  Q_ARG(QString, message));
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
    app.setApplicationName("OpenRoom");
    app.setApplicationVersion("1.0.0");
    app.setOrganizationName("ZoomLab");

    const QString logPath = initializeLogging();
    qInstallMessageHandler(openRoomMessageHandler);
    if (logPath.isEmpty()) {
        qWarning() << "[OpenRoom] Persistent log file could not be opened; continuing with terminal logging only.";
    } else {
        qInfo().noquote() << "[OpenRoom] Persistent log:" << logPath;
    }

    QCommandLineParser parser;
    parser.setApplicationDescription("OpenRoom Native Linux / ARM Dual-Display Zoom Room Appliance");
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption kioskOption(QStringList() << "k" << "kiosk", "Launch in full-screen appliance kiosk mode");
    parser.addOption(kioskOption);

    QCommandLineOption splitOption(QStringList() << "s" << "split", "Force side-by-side split on primary screen (desktop testing)");
    parser.addOption(splitOption);

    QCommandLineOption jwtOption(QStringList() << "j" << "jwt", "Authenticate using Zoom Meeting SDK JWT token", "token");
    parser.addOption(jwtOption);

    QCommandLineOption debugOption(QStringList() << "d" << "debug", "Show live backend debug terminal overlay on startup");
    parser.addOption(debugOption);

    parser.process(app);

    bool isKiosk = parser.isSet(kioskOption);
    bool forceSplit = parser.isSet(splitOption);

    if (parser.isSet(jwtOption)) {
        const QString jwtToken = parser.value(jwtOption).trimmed();
        if (!jwtToken.isEmpty()) {
            qputenv("OPENROOM_MEETING_SDK_JWT", jwtToken.toUtf8());
            qInfo() << "[OpenRoom] JWT token supplied via --jwt command line option";
        }
    }

    RoomEngine *engine = new RoomEngine(&app);
    if (!engine->initialize()) {
        qCritical() << "Failed to initialize RoomEngine";
        return 1;
    }

    if (parser.isSet(jwtOption)) {
        const QString jwtToken = parser.value(jwtOption).trimmed();
        if (!jwtToken.isEmpty()) {
            engine->authenticateWithJwt(jwtToken);
        }
    }

    const QList<QScreen*> screens = QGuiApplication::screens();
    qInfo() << "==========================================================";
    qInfo() << " OpenRoom Native C++ / Qt 6 Appliance";
    qInfo() << " Detected Display Count:" << screens.size();
    for (int i = 0; i < screens.size(); ++i) {
        QRect geo = screens[i]->geometry();
        qInfo() << QString(" Display %1: %2x%3 at (%4, %5) Primary: %6")
                   .arg(i).arg(geo.width()).arg(geo.height()).arg(geo.x()).arg(geo.y())
                   .arg(screens[i] == QGuiApplication::primaryScreen());
    }
    qInfo() << "==========================================================";

    QScreen *primaryScreen = QGuiApplication::primaryScreen();
    QScreen *secondaryScreen = (screens.size() > 1) ? (screens[0] == primaryScreen ? screens[1] : screens[0]) : nullptr;

    // 1. Create TV Video Wall Window (Screen 1)
    QQuickView *tvView = new QQuickView();
    tvView->setTitle("OpenRoom - TV Display (Screen 1)");
    auto *videoProvider = new MeetingVideoProvider();
    tvView->engine()->addImageProvider(QStringLiteral("meetingvideo"), videoProvider);
    engine->setVideoProvider(videoProvider);
    tvView->rootContext()->setContextProperty("room", engine);
    tvView->rootContext()->setContextProperty("windowTarget", "tv");
    tvView->setResizeMode(QQuickView::SizeRootObjectToView);
    tvView->setSource(QUrl("qrc:/MainTV.qml"));

    // 2. Create Desk Controller Window (Screen 2)
    QQuickView *controllerView = new QQuickView();
    controllerView->setTitle("OpenRoom - Desk Monitor Controller (Screen 2)");
    controllerView->rootContext()->setContextProperty("room", engine);
    controllerView->rootContext()->setContextProperty("windowTarget", "monitor");
    controllerView->setResizeMode(QQuickView::SizeRootObjectToView);
    controllerView->setSource(QUrl("qrc:/MainController.qml"));

    // Window positioning logic
    if (secondaryScreen && !forceSplit) {
        // Multi-display mode
        tvView->setScreen(primaryScreen);
        QRect pGeo = primaryScreen->availableGeometry();
        tvView->setGeometry(pGeo);

        controllerView->setScreen(secondaryScreen);
        QRect sGeo = secondaryScreen->availableGeometry();
        controllerView->setGeometry(sGeo);

        if (isKiosk) {
            tvView->showFullScreen();
            controllerView->showFullScreen();
        } else {
            tvView->show();
            controllerView->show();
        }
    } else {
        // Single display / Side-by-side desktop mode
        QRect pGeo = primaryScreen->availableGeometry();
        int tvWidth = static_cast<int>(pGeo.width() * 0.58);
        int ctrlWidth = pGeo.width() - tvWidth - 16;
        int winHeight = qMin(850, pGeo.height() - 40);

        tvView->setGeometry(pGeo.x(), pGeo.y(), tvWidth, winHeight);
        controllerView->setGeometry(pGeo.x() + tvWidth + 10, pGeo.y(), ctrlWidth, winHeight);

        tvView->show();
        controllerView->show();
    }

    // 3. Create Pop-Out Debug Terminal Window
    QQuickView *terminalView = new QQuickView();
    terminalView->setTitle("OpenRoom - Live Diagnostics & Debug Terminal");
    terminalView->rootContext()->setContextProperty("room", engine);
    terminalView->setResizeMode(QQuickView::SizeRootObjectToView);
    terminalView->setSource(QUrl("qrc:/components/DebugTerminal.qml"));

    QRect pGeo = primaryScreen->availableGeometry();
    int termWidth = qMin(840, static_cast<int>(pGeo.width() * 0.55));
    int termHeight = qMin(520, static_cast<int>(pGeo.height() * 0.5));
    int termX = pGeo.x() + (pGeo.width() - termWidth) / 2;
    int termY = pGeo.y() + pGeo.height() - termHeight - 20;
    terminalView->setGeometry(termX, termY, termWidth, termHeight);

    // Pop out the terminal window automatically on startup
    terminalView->show();
    terminalView->raise();

    QObject::connect(engine, &RoomEngine::debugTerminalVisibleChanged, [engine, terminalView]() {
        if (engine->debugTerminalVisible()) {
            terminalView->show();
            terminalView->raise();
            terminalView->requestActivate();
        } else {
            terminalView->hide();
        }
    });

    // Connect Window Controls from RoomEngine
    QObject::connect(engine, &RoomEngine::requestWindowMinimize, [&app, tvView, controllerView](const QString &target) {
        if (target == "tv" || target == "both") {
            tvView->showMinimized();
        }
        if (target == "monitor" || target == "both") {
            controllerView->showMinimized();
        }
    });

    QObject::connect(engine, &RoomEngine::requestKioskMode, [tvView, controllerView](bool enabled) {
        if (enabled) {
            tvView->showFullScreen();
            controllerView->showFullScreen();
        } else {
            tvView->showNormal();
            controllerView->showNormal();
        }
    });

    QObject::connect(engine, &RoomEngine::requestWindowVisibility, [tvView, controllerView](const QString &target, bool visible) {
        if (target == "tv") {
            if (visible) tvView->show(); else tvView->hide();
        } else if (target == "monitor") {
            if (visible) controllerView->show(); else controllerView->hide();
        }
    });

    QObject::connect(&app, &QGuiApplication::aboutToQuit, [engine, tvView, controllerView, terminalView]() {
        engine->setVideoProvider(nullptr);
        tvView->close();
        controllerView->close();
        terminalView->close();
        delete tvView;
        delete controllerView;
        delete terminalView;
    });

    return app.exec();
}
