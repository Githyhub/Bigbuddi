#include "RtmsVideoSource.h"
#include "RtmsVideoDecoder.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMutex>
#include <QMutexLocker>
#include <QRegularExpression>
#include <QThread>
#include <QUrl>
#include <cstdint>
#include <mutex>
#include "rtms_sdk.h"

namespace {
std::mutex providerMutex;
constexpr auto defaultCaFile = "/etc/ssl/certs/ca-certificates.crt";
}

bool RtmsSessionConfig::load(const QString &path, RtmsSessionConfig &result,
                             QString &error, const QString &expectedMeetingNumber)
{
    QFile file(path);
    if (path.isEmpty() || !file.open(QIODevice::ReadOnly)) {
        error = QStringLiteral("Set OPENROOM_RTMS_SESSION_FILE to a readable signed RTMS session JSON file.");
        return false;
    }
    if (file.size() > 65536) {
        error = QStringLiteral("RTMS session file exceeds 64 KiB.");
        return false;
    }
    QJsonParseError parseError;
    const auto document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        error = QStringLiteral("RTMS session file must contain a JSON object.");
        return false;
    }
    const auto object = document.object();
    RtmsSessionConfig config;
    config.meetingUuid = object.value("meeting_uuid").toString().toUtf8();
    config.streamId = object.value("rtms_stream_id").toString().toUtf8();
    config.signature = object.value("signature").toString().toUtf8();
    config.serverUrl = object.value("server_urls").toString().toUtf8();
    config.meetingNumber = object.value("meeting_number").toString();
    config.caFile = object.value("ca_file").toString(QString::fromLatin1(defaultCaFile)).toUtf8();
    const auto codec = object.value("codec").toString(QStringLiteral("h264"));
    config.jpeg = codec == "jpeg";
    const QUrl url(QString::fromUtf8(config.serverUrl));
    if (config.meetingUuid.isEmpty() || config.streamId.isEmpty() || config.signature.isEmpty()
        || config.meetingUuid.size() > 1024 || config.streamId.size() > 1024
        || config.signature.size() > 1024 || config.meetingUuid.contains('\0')
        || config.streamId.contains('\0') || config.signature.contains('\0')
        || config.serverUrl.contains('\0') || config.caFile.contains('\0')
        || !url.isValid() || url.scheme() != "wss" || url.host().isEmpty()
        || !url.userInfo().isEmpty() || url.hasFragment()
        || (codec != "jpeg" && codec != "h264")) {
        error = QStringLiteral("RTMS requires meeting_uuid, rtms_stream_id, signature, a wss server_urls, and codec h264 or jpeg.");
        return false;
    }
    if (!expectedMeetingNumber.isEmpty()) {
        auto normalized = [](QString number) {
            return number.remove(QRegularExpression(QStringLiteral("[\\s-]")));
        };
        if (normalized(config.meetingNumber) != normalized(expectedMeetingNumber)) {
            error = QStringLiteral("RTMS session meeting_number does not match the joined meeting.");
            return false;
        }
    }
    QFile ca(QString::fromUtf8(config.caFile));
    if (!ca.open(QIODevice::ReadOnly)) {
        error = QStringLiteral("RTMS CA bundle is not readable; set ca_file in the session JSON.");
        return false;
    }
    result = config;
    error.clear();
    return true;
}

class RtmsWorker final : public QThread, public rtms_sdk_sink
{
public:
    explicit RtmsWorker(RtmsSessionConfig config) : config(std::move(config)),
        decoder(this->config.jpeg ? RtmsVideoDecoder::Codec::Jpeg : RtmsVideoDecoder::Codec::H264) {}
    QImage takeFrame() {
        QMutexLocker lock(&frameMutex);
        QImage result;
        result.swap(latestFrame);
        return result;
    }
    void on_join_confirm(int reason) override {
        if (reason != RTMS_SDK_OK) {
            report(QStringLiteral("RTMS join rejected (code %1). Check app authorization and session freshness.").arg(reason));
            requestInterruption();
        } else {
            report(QStringLiteral("RTMS connected; waiting for active-speaker video."));
        }
    }
    void on_audio_data(unsigned char *, int, uint64_t, rtms_metadata *) override {}
    void on_video_data(unsigned char *data, int size, uint64_t, rtms_metadata *) override {
        if (requestStopped) return;
        const bool ok = decoder.decode(data, size, [this](const QImage &image) {
            QMutexLocker lock(&frameMutex);
            latestFrame = image; // Bounded mailbox: the GUI consumes only the latest frame.
        });
        if (!ok && !decodeWarning) {
            decodeWarning = true;
            report(QStringLiteral("RTMS video could not be decoded; check the negotiated codec."));
        }
    }
    void on_session_update(int operation, session_info *) override {
        if (operation == SESSION_PAUSE || operation == SESSION_STOP || operation == STREAM_STOP) {
            clearFrame();
            report(QStringLiteral("RTMS video is paused or stopped."));
        } else if (operation == SESSION_RESUME) {
            report(QStringLiteral("RTMS resumed; waiting for video."));
        }
    }
    void on_stream_update(int operation, session_info *session) override {
        on_session_update(operation, session);
    }
    void on_participant_video(std::vector<int>, bool isOn) override {
        // Video-off events may refer to another user; do not discard an active feed here.
        Q_UNUSED(isOn)
    }
    void on_leave(int reason) override {
        clearFrame();
        report(QStringLiteral("RTMS disconnected (code %1). Load a current session and reconnect.").arg(reason));
        requestInterruption();
    }
    std::function<void(const QString &)> report;
    std::function<void()> clear;
private:
    void clearFrame() {
        { QMutexLocker lock(&frameMutex); latestFrame = {}; }
        clear();
    }
    void run() override {
        std::unique_lock lock(providerMutex, std::try_to_lock);
        if (!lock.owns_lock()) {
            report(QStringLiteral("Only one RTMS receiver may run in this process."));
            return;
        }
        auto *provider = rtms_sdk_provider::instance();
        int result = provider->init(config.caFile.constData(), true);
        if (result != RTMS_SDK_OK) {
            report(QStringLiteral("RTMS initialization failed (code %1).").arg(result));
            return;
        }
        auto *sdk = provider->create_sdk();
        if (!sdk) {
            report(QStringLiteral("RTMS could not create a receiver."));
            provider->uninit();
            return;
        }
        video_parameters video{};
        video.content_type = 3; // RAW_VIDEO: encoded image/H.264 payload, not RTP.
        video.codec = config.jpeg ? 5 : 7;
        video.resolution = 2; // 720p
        video.data_opt = 3; // Single active speaker
        video.fps = config.jpeg ? 5 : 25;
        media_parameters media{};
        media.video_param = &video;
        result = sdk->config(&media, SDK_VIDEO, 0);
        if (result == RTMS_SDK_OK) result = sdk->open(this);
        if (result == RTMS_SDK_OK && !isInterruptionRequested())
            result = sdk->join(config.meetingUuid.constData(), config.streamId.constData(),
                config.signature.constData(), config.serverUrl.constData(), 10000);
        if (result != RTMS_SDK_OK)
            report(QStringLiteral("RTMS connection failed (code %1).").arg(result));
        while (result == RTMS_SDK_OK && !isInterruptionRequested()) {
            // The SDK sample does not define poll's return as an error code.
            // Connection failures/end-of-stream are delivered through sink callbacks.
            sdk->poll();
            msleep(5);
        }
        requestStopped = true;
        sdk->leave(0);
        provider->release_sdk(sdk);
        provider->uninit();
        config.signature.fill('\0');
        config.signature.clear();
        clearFrame();
    }
    RtmsSessionConfig config;
    RtmsVideoDecoder decoder;
    QMutex frameMutex;
    QImage latestFrame;
    bool requestStopped = false;
    bool decodeWarning = false;
};

RtmsVideoSource::RtmsVideoSource(QObject *parent) : QObject(parent)
{
    m_deliveryTimer.setInterval(33);
    connect(&m_deliveryTimer, &QTimer::timeout, this, [this]() {
        if (!m_worker) return;
        const auto image = m_worker->takeFrame();
        if (image.isNull()) return;
        m_hasFrame = true;
        ++m_revision;
        m_status = QStringLiteral("RTMS active-speaker video");
        emit frameReady(image);
        emit changed();
    });
}

RtmsVideoSource::~RtmsVideoSource() { stop(); }

void RtmsVideoSource::setStatus(const QString &status)
{
    m_status = status;
    emit changed();
}

bool RtmsVideoSource::start(const QString &file, const QString &expectedMeetingNumber)
{
    stop();
    m_sessionFile = file;
    m_expectedMeetingNumber = expectedMeetingNumber;
    RtmsSessionConfig config;
    QString error;
    if (!RtmsSessionConfig::load(file, config, error, expectedMeetingNumber)) {
        setStatus(error);
        return false;
    }
    m_worker = std::make_unique<RtmsWorker>(std::move(config));
    const auto generation = m_generation;
    m_worker->report = [this, generation](const QString &message) {
        QMetaObject::invokeMethod(this, [this, generation, message]() {
            if (m_worker && m_generation == generation) setStatus(message);
        }, Qt::QueuedConnection);
    };
    m_worker->clear = [this, generation]() {
        QMetaObject::invokeMethod(this, [this, generation]() {
            if (!m_worker || m_generation != generation) return;
            m_hasFrame = false;
            emit frameCleared();
            emit changed();
        }, Qt::QueuedConnection);
    };
    connect(m_worker.get(), &QThread::finished, this, [this, generation]() {
        if (m_generation == generation) m_deliveryTimer.stop();
    });
    setStatus(QStringLiteral("Connecting to the authorized RTMS stream…"));
    m_deliveryTimer.start();
    m_worker->start();
    return true;
}

void RtmsVideoSource::stop()
{
    ++m_generation;
    m_deliveryTimer.stop();
    if (m_worker) {
        m_worker->requestInterruption();
        m_worker->wait();
        m_worker.reset();
    }
    m_hasFrame = false;
    emit frameCleared();
    setStatus(QStringLiteral("RTMS is stopped."));
}

bool RtmsVideoSource::sdkSmokeTest(QString &error)
{
    std::unique_lock lock(providerMutex, std::try_to_lock);
    if (!lock.owns_lock()) { error = QStringLiteral("RTMS receiver is already running."); return false; }
    auto *provider = rtms_sdk_provider::instance();
    const int result = provider->init(defaultCaFile, true);
    if (result != RTMS_SDK_OK) { error = QStringLiteral("RTMS init failed: %1").arg(result); return false; }
    auto *sdk = provider->create_sdk();
    int configured = RTMS_SDK_FAILURE;
    if (sdk) {
        video_parameters video{};
        video.content_type = 3;
        video.codec = 7;
        video.resolution = 2;
        video.data_opt = 3;
        video.fps = 25;
        media_parameters media{};
        media.video_param = &video;
        configured = sdk->config(&media, SDK_VIDEO, 0);
        provider->release_sdk(sdk);
    }
    provider->uninit();
    if (!sdk) error = QStringLiteral("RTMS create_sdk failed.");
    else if (configured != RTMS_SDK_OK) error = QStringLiteral("RTMS video config failed: %1").arg(configured);
    return sdk && configured == RTMS_SDK_OK;
}
