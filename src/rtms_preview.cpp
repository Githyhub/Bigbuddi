#include "RtmsVideoSource.h"
#include "MeetingVideoProvider.h"
#include <QCommandLineParser>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QTimer>
#include <cstdio>

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    QCoreApplication::setApplicationName("openroom_rtms_preview");
    QCommandLineParser parser;
    parser.setApplicationDescription("Native RTMS active-speaker preview; no Meeting SDK or recording file.");
    parser.addHelpOption();
    parser.addOption({"session", "Signed session JSON file from your trusted RTMS backend.", "file"});
    parser.addOption({"sdk-smoke-test", "Initialize the real RTMS library, create/release a client, and exit without connecting."});
    parser.addOption({"quit-after", "Exit after this many milliseconds (for smoke tests).", "ms"});
    parser.process(app);
    if (parser.isSet("sdk-smoke-test")) {
        QString error;
        const bool ok = RtmsVideoSource::sdkSmokeTest(error);
        std::fprintf(ok ? stdout : stderr, "%s\n", ok ? "RTMS SDK initialization/create/release passed."
            : error.toUtf8().constData());
        return ok ? 0 : 1;
    }
    RtmsVideoSource source;
    QQmlApplicationEngine engine;
    auto *provider = new MeetingVideoProvider;
    engine.addImageProvider("meetingvideo", provider);
    QObject::connect(&source, &RtmsVideoSource::frameReady, &engine,
        [provider](const QImage &image) { provider->updateFrame(1, image); });
    QObject::connect(&source, &RtmsVideoSource::frameCleared, &engine,
        [provider]() { provider->clear(); });
    engine.rootContext()->setContextProperty("rtmsSource", &source);
    const auto sessionFile = parser.isSet("session") ? parser.value("session")
        : qEnvironmentVariable("OPENROOM_RTMS_SESSION_FILE");
    QObject::connect(&engine, &QQmlApplicationEngine::quit, &app, &QCoreApplication::quit);
    engine.load(QUrl(QStringLiteral("qrc:/RtmsPreview.qml")));
    if (engine.rootObjects().isEmpty()) return 1;
    source.start(sessionFile);
    if (parser.isSet("quit-after")) {
        bool ok = false;
        const int duration = parser.value("quit-after").toInt(&ok);
        if (!ok || duration <= 0) return 2;
        QTimer::singleShot(duration, &app, &QCoreApplication::quit);
    }
    const int result = app.exec();
    source.stop(); // Clear provider before QQmlApplicationEngine destroys it.
    return result;
}
