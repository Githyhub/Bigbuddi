#include "RtmsVideoDecoder.h"
#include "RtmsVideoSource.h"
#include "MeetingVideoProvider.h"
#include <QBuffer>
#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QTemporaryDir>
#include <QTimer>
#include <cstdio>
#include <cstdlib>

static void check(bool ok, const char *message)
{
    if (!ok) { std::fprintf(stderr, "FAIL: %s\n", message); std::exit(1); }
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    if (argc == 2) {
        RtmsVideoSource receiver;
        bool delivered = false;
        QObject::connect(&receiver, &RtmsVideoSource::frameReady, &app, [&](const QImage &image) {
            check(image.size() == QSize(64, 48) && image.pixelColor(20, 20).red() > 220,
                  "real SDK callback delivers decodable video");
            delivered = true;
            QTimer::singleShot(0, &app, &QCoreApplication::quit);
        });
        check(receiver.start(QString::fromLocal8Bit(argv[1])), "start receiver with loopback session");
        QTimer::singleShot(12000, &app, &QCoreApplication::quit);
        app.exec();
        if (!delivered) std::fprintf(stderr, "Receiver status: %s\n", qPrintable(receiver.status()));
        receiver.stop();
        check(delivered && !receiver.hasFrame(), "real SDK streaming and shutdown clear frame");
        std::puts("Real RTMS SDK loopback video callback/decoder pipeline passed.");
        return 0;
    }
    QTemporaryDir temporary;
    check(temporary.isValid(), "temporary directory");
    const auto configPath = temporary.filePath("session.json");
    const auto caPath = temporary.filePath("ca.pem");
    QFile ca(caPath);
    check(ca.open(QIODevice::WriteOnly), "create CA fixture");
    ca.write("fixture"); ca.close();
    QJsonObject object{{"meeting_uuid", "test-uuid"}, {"rtms_stream_id", "test-stream"},
        {"signature", "NEVER-LOG-THIS"}, {"server_urls", "wss://localhost:443/signaling"},
        {"meeting_number", "12345678901"}, {"ca_file", caPath}};
    auto save = [&]() {
        QFile file(configPath);
        check(file.open(QIODevice::WriteOnly), "create config fixture");
        file.write(QJsonDocument(object).toJson());
    };
    save();
    RtmsSessionConfig config;
    QString error;
    check(RtmsSessionConfig::load(configPath, config, error, "123 4567 8901"), "valid config and normalized meeting number");
    check(!RtmsSessionConfig::load(configPath, config, error, "99999999999"), "reject another meeting");
    for (const auto *url : {"http://localhost", "ws://localhost", "wss://user:secret@localhost", "wss://localhost/#fragment"}) {
        object["server_urls"] = url; save();
        check(!RtmsSessionConfig::load(configPath, config, error), "reject unsafe signaling URL");
        check(!error.contains("NEVER-LOG-THIS") && !error.contains("secret"), "errors redact credentials");
    }
    object["server_urls"] = "wss://localhost";
    object["codec"] = "unknown"; save();
    check(!RtmsSessionConfig::load(configPath, config, error), "reject unknown video codec");
    object["codec"] = "jpeg"; save();
    check(RtmsSessionConfig::load(configPath, config, error) && config.jpeg, "JPEG configuration");
    object["signature"] = QString("bad") + QChar(0) + "signature"; save();
    check(!RtmsSessionConfig::load(configPath, config, error), "reject NUL in SDK C-string parameters");
    RtmsVideoSource source;
    check(!source.start(temporary.filePath("missing.json")), "missing session fails without connecting");
    check(!source.hasFrame(), "missing session has no stale frame");

    QImage original(64, 48, QImage::Format_RGB888);
    original.fill(Qt::red);
    QByteArray jpeg;
    QBuffer buffer(&jpeg);
    buffer.open(QIODevice::WriteOnly);
    check(original.save(&buffer, "JPEG"), "create JPEG fixture");
    RtmsVideoDecoder jpegDecoder(RtmsVideoDecoder::Codec::Jpeg);
    QImage jpegFrame;
    check(jpegDecoder.decode(reinterpret_cast<const unsigned char *>(jpeg.constData()), jpeg.size(),
        [&](const QImage &image) { jpegFrame = image; }), "decode JPEG callback payload");
    jpeg.fill('\0');
    check(jpegFrame.size() == QSize(64, 48) && jpegFrame.pixelColor(20, 20).red() > 220,
          "decoded frame owns its pixels after SDK buffer reuse");
    check(!jpegDecoder.decode(nullptr, 10, [](const QImage &) {}), "reject missing data");
    const unsigned char garbage[] = {1, 2, 3};
    check(!jpegDecoder.decode(garbage, 3, [](const QImage &) {}), "reject malformed image");
    check(!jpegDecoder.decode(garbage, 17000000, [](const QImage &) {}), "reject oversized payload before reading");

    const auto h264Path = temporary.filePath("test.h264");
    QProcess ffmpeg;
    ffmpeg.start("ffmpeg", {"-v", "error", "-f", "lavfi", "-i", "color=c=red:s=64x48:r=25",
        "-frames:v", "4", "-c:v", "libx264", "-threads", "1", "-preset", "ultrafast",
        "-tune", "zerolatency", "-f", "h264", h264Path});
    check(ffmpeg.waitForFinished(15000) && ffmpeg.exitCode() == 0, "generate H264 fixture with FFmpeg");
    QFile h264(h264Path);
    check(h264.open(QIODevice::ReadOnly), "read H264 fixture");
    const auto bytes = h264.readAll();
    RtmsVideoDecoder h264Decoder(RtmsVideoDecoder::Codec::H264);
    int frames = 0;
    QImage lastFrame;
    auto receive = [&](const QImage &image) {
        check(image.size() == QSize(64, 48), "decoded H264 frame dimensions");
        check(image.pixelColor(20, 20).red() > 220, "H264 YUV-to-RGB conversion");
        lastFrame = image;
        ++frames;
    };
    for (int offset = 0; offset < bytes.size(); offset += 113) {
        check(h264Decoder.decode(reinterpret_cast<const unsigned char *>(bytes.constData() + offset),
            qMin(113, static_cast<int>(bytes.size()) - offset), receive), "decode fragmented H264 stream");
    }
    h264Decoder.flush(receive);
    check(frames == 4, "all four H264 frames decoded including buffered final frame");
    MeetingVideoProvider provider;
    provider.updateFrame(1, lastFrame);
    check(provider.requestImage("1?frame=42", nullptr, {}).pixelColor(20, 20).red() > 220,
          "decoded H264 reaches the existing Qt image provider");
    provider.clear();
    check(provider.requestImage("1", nullptr, {}).size() == QSize(16, 9), "disconnect clears displayed frame");
    std::puts("RTMS configuration, JPEG/H264 decoding, frame ownership, and Qt provider tests passed.");
    return 0;
}
