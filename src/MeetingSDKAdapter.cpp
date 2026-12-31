#include "MeetingSDKAdapter.h"
#include <atomic>
#include <chrono>

#include <QDateTime>
#include <QDebug>
#include <QFile>
#include <QGuiApplication>
#include "BrowserLauncher.h"
#include "PublicOAuthConfig.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QHostAddress>
#include <QMessageAuthenticationCode>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QScreen>
#include <QSettings>
#include <QTcpServer>
#include <QTcpSocket>
#include <QThread>
#include <QTransform>
#include <QUrlQuery>
#include <QVariantMap>

#ifdef USE_NATIVE_MEETING_SDK
#include <qt6keychain/keychain.h>
#include "meeting_service_components/meeting_chat_interface.h"
#include "meeting_service_components/meeting_waiting_room_interface.h"
#include <X11/Xlib.h>
#endif

#ifdef USE_NATIVE_MEETING_SDK

namespace {

constexpr auto keychainService = "OpenRoom Meeting SDK";
constexpr auto keychainSecretKey = "client-secret";
constexpr auto settingsClientIdKey = "meetingSdk/clientId";
constexpr auto oauthKeychainService = "OpenRoom Zoom OAuth";
constexpr auto oauthLegacyKeychainSecretKey = "client-secret";
constexpr auto oauthKeychainRefreshTokenKey = "refresh-token";
constexpr auto oauthSettingsClientIdKey = "oauth/clientId";
constexpr auto zoomOAuthBaseUrl = "https://zoom.us";
constexpr auto zoomApiBaseUrl = "https://api.zoom.us";

struct VideoQuality {
    ZOOMSDK::ZoomSDKResolution resolution;
    int maximumFeeds;
    int frameIntervalMs;
    unsigned int cameraFps;
};

constexpr VideoQuality videoQuality[] = {
    {ZOOMSDK::ZoomSDKResolution_360P, 9, 100, 20},
    {ZOOMSDK::ZoomSDKResolution_180P, 4, 150, 12},
    {ZOOMSDK::ZoomSDKResolution_90P, 2, 240, 8},
};

bool readCpuTimes(quint64 &busy, quint64 &total)
{
    QFile stat(QStringLiteral("/proc/stat"));
    if (!stat.open(QIODevice::ReadOnly)) return false;
    const auto fields = stat.readLine().simplified().split(' ');
    if (fields.size() < 9 || fields[0] != "cpu") return false;

    busy = total = 0;
    // The first eight counters exclude guest times already counted under user/nice.
    for (int index = 1; index <= 8; ++index) {
        bool valid = false;
        const quint64 ticks = fields[index].toULongLong(&valid);
        if (!valid) return false;
        total += ticks;
        if (index != 4 && index != 5) busy += ticks; // Exclude idle and I/O wait.
    }
    return true;
}

QByteArray primaryMonitorId()
{
#if QT_CONFIG(xcb)
    if (!qGuiApp) return {};
    const auto *x11 = qGuiApp->nativeInterface<QNativeInterface::QX11Application>();
    auto *screen = QGuiApplication::primaryScreen();
    if (!x11 || !screen || !x11->display()) return {};

    auto *display = x11->display();
    const int screenNumber = XDefaultScreen(display);
    QByteArray displayName = XDisplayString(display);
    // Xlib may include ".screen" after the display number. Zoom takes it separately.
    const auto suffix = displayName.indexOf('.', displayName.lastIndexOf(':') + 1);
    if (suffix >= 0) displayName.truncate(suffix);

    const QRect geometry = screen->geometry();
    const qreal scale = screen->devicePixelRatio();
    return QStringLiteral("%1-%2(%3,%4,%5,%6)-%7")
        .arg(QString::fromLatin1(displayName)).arg(screenNumber)
        .arg(geometry.x()).arg(geometry.y())
        .arg(qRound(geometry.width() * scale)).arg(qRound(geometry.height() * scale))
        .arg(static_cast<qulonglong>(XRootWindow(display, screenNumber))).toLatin1();
#else
    return {};
#endif
}

QByteArray base64Url(const QByteArray &data)
{
    return data.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
}

QString fromZoomString(const zchar_t *value)
{
    return value ? QString::fromUtf8(value) : QString();
}

bool succeeded(ZOOMSDK::SDKError error)
{
    return error == ZOOMSDK::SDKERR_SUCCESS;
}

QString authResultText(ZOOMSDK::AuthResult result)
{
    switch (result) {
    case ZOOMSDK::AUTHRET_SUCCESS: return QStringLiteral("success");
    case ZOOMSDK::AUTHRET_KEYORSECRETEMPTY: return QStringLiteral("client ID or secret is empty");
    case ZOOMSDK::AUTHRET_KEYORSECRETWRONG: return QStringLiteral("client ID or secret is incorrect");
    case ZOOMSDK::AUTHRET_ACCOUNTNOTSUPPORT: return QStringLiteral("Zoom account is not supported");
    case ZOOMSDK::AUTHRET_ACCOUNTNOTENABLESDK: return QStringLiteral("Meeting SDK is not enabled for this account");
    case ZOOMSDK::AUTHRET_UNKNOWN: return QStringLiteral("unknown authentication error");
    case ZOOMSDK::AUTHRET_SERVICE_BUSY: return QStringLiteral("Zoom authentication service is busy");
    case ZOOMSDK::AUTHRET_NONE: return QStringLiteral("no authentication result");
    case ZOOMSDK::AUTHRET_OVERTIME: return QStringLiteral("authentication timed out");
    case ZOOMSDK::AUTHRET_NETWORKISSUE: return QStringLiteral("network error while contacting Zoom");
    case ZOOMSDK::AUTHRET_CLIENT_INCOMPATIBLE: return QStringLiteral("account does not support this SDK version");
    case ZOOMSDK::AUTHRET_JWTTOKENWRONG: return QStringLiteral("JWT was rejected");
    case ZOOMSDK::AUTHRET_LIMIT_EXCEEDED_EXCEPTION: return QStringLiteral("authentication rate limit exceeded");
    }
    return QStringLiteral("unrecognized authentication result");
}

QJsonObject decodeJwtPart(const QString &encoded, const char *partName)
{
    const QByteArray decoded = QByteArray::fromBase64(
        encoded.toLatin1(),
        QByteArray::Base64UrlEncoding | QByteArray::AbortOnBase64DecodingErrors);
    if (decoded.isEmpty()) {
        qWarning().noquote() << "[Meeting SDK][Auth] Could not decode JWT" << partName << "as base64url.";
        return {};
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(decoded, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        qWarning().noquote() << "[Meeting SDK][Auth] JWT" << partName
                             << "is not a JSON object:" << parseError.errorString();
        return {};
    }
    return document.object();
}

void logJwtDiagnostics(const QString &jwt, quint64 attempt)
{
    const QStringList parts = jwt.split(QLatin1Char('.'));
    if (parts.size() != 3) {
        qWarning().noquote() << "[Meeting SDK][Auth] Attempt" << attempt
                             << "has" << parts.size() << "JWT parts; expected 3.";
        return;
    }

    const QJsonObject header = decodeJwtPart(parts.at(0), "header");
    const QJsonObject payload = decodeJwtPart(parts.at(1), "payload");
    if (header.isEmpty() || payload.isEmpty()) {
        return;
    }

    const qint64 now = QDateTime::currentSecsSinceEpoch();
    const qint64 issuedAt = payload.value(QStringLiteral("iat")).toVariant().toLongLong();
    const qint64 expiresAt = payload.value(QStringLiteral("exp")).toVariant().toLongLong();
    const qint64 tokenExpiresAt = payload.value(QStringLiteral("tokenExp")).toVariant().toLongLong();
    const bool hasAppKey = payload.value(QStringLiteral("appKey")).isString()
        && !payload.value(QStringLiteral("appKey")).toString().isEmpty();
    const bool boundToMeeting = payload.contains(QStringLiteral("mn"));
    const bool hasRole = payload.contains(QStringLiteral("role"));

    qInfo().noquote() << "[Meeting SDK][Auth] Attempt" << attempt
                      << "JWT metadata:"
                      << "alg=" + header.value(QStringLiteral("alg")).toString(QStringLiteral("missing"))
                      << "appKey=" + QString(hasAppKey ? QStringLiteral("present") : QStringLiteral("missing"))
                      << "meeting=" + QString(boundToMeeting ? QStringLiteral("bound") : QStringLiteral("not-bound"))
                      << "role=" + QString(hasRole ? QString::number(payload.value(QStringLiteral("role")).toInt())
                                                    : QStringLiteral("missing"))
                      << "lifetime=" + QString::number(expiresAt - issuedAt) + "s"
                      << "expires-in=" + QString::number(expiresAt - now) + "s"
                      << "tokenExp-in=" + QString::number(tokenExpiresAt - now) + "s";

    if (header.value(QStringLiteral("alg")).toString() != QStringLiteral("HS256")) {
        qWarning() << "[Meeting SDK][Auth] JWT algorithm is not HS256.";
    }
    if (!hasAppKey || issuedAt <= 0 || expiresAt <= 0 || tokenExpiresAt <= 0) {
        qWarning() << "[Meeting SDK][Auth] JWT is missing one or more required native SDK claims: appKey, iat, exp, tokenExp.";
    }
    if (issuedAt > now + 60) {
        qWarning() << "[Meeting SDK][Auth] JWT iat is in the future; verify the Jetson clock.";
    }
    if (expiresAt <= now || tokenExpiresAt <= now) {
        qWarning() << "[Meeting SDK][Auth] JWT is already expired according to the Jetson clock.";
    }
    if (expiresAt - issuedAt < 1800) {
        qWarning() << "[Meeting SDK][Auth] JWT lifetime is under Zoom's 30-minute minimum.";
    }
    if (expiresAt - issuedAt > 172800) {
        qWarning() << "[Meeting SDK][Auth] JWT lifetime exceeds Zoom's recommended 48-hour maximum.";
    }
}

int clampVideoChannel(int value)
{
    return qBound(0, value, 255);
}

QImage convertI420Frame(YUVRawDataI420 *data)
{
    if (!data) {
        return {};
    }

    const int width = static_cast<int>(data->GetStreamWidth());
    const int height = static_cast<int>(data->GetStreamHeight());
    const auto *yPlane = reinterpret_cast<const uchar *>(data->GetYBuffer());
    const auto *uPlane = reinterpret_cast<const uchar *>(data->GetUBuffer());
    const auto *vPlane = reinterpret_cast<const uchar *>(data->GetVBuffer());
    if (width <= 0 || height <= 0 || width > 4096 || height > 2160
        || !yPlane || !uPlane || !vPlane) {
        return {};
    }

    QImage image(width, height, QImage::Format_RGB888);
    if (image.isNull()) {
        return {};
    }

    const int chromaStride = (width + 1) / 2;
    const bool limitedRange = data->IsLimitedI420();
    for (int row = 0; row < height; ++row) {
        const uchar *yRow = yPlane + row * width;
        const uchar *uRow = uPlane + (row / 2) * chromaStride;
        const uchar *vRow = vPlane + (row / 2) * chromaStride;
        uchar *rgb = image.scanLine(row);

        for (int column = 0; column < width; ++column) {
            const int y = yRow[column];
            const int u = uRow[column / 2] - 128;
            const int v = vRow[column / 2] - 128;
            int red;
            int green;
            int blue;

            if (limitedRange) {
                const int luma = qMax(0, y - 16);
                red = (298 * luma + 409 * v + 128) >> 8;
                green = (298 * luma - 100 * u - 208 * v + 128) >> 8;
                blue = (298 * luma + 516 * u + 128) >> 8;
            } else {
                red = y + ((359 * v) >> 8);
                green = y - ((88 * u + 183 * v) >> 8);
                blue = y + ((454 * u) >> 8);
            }

            rgb[column * 3] = static_cast<uchar>(clampVideoChannel(red));
            rgb[column * 3 + 1] = static_cast<uchar>(clampVideoChannel(green));
            rgb[column * 3 + 2] = static_cast<uchar>(clampVideoChannel(blue));
        }
    }

    const unsigned int rotation = data->GetRotation();
    int angle = 0;
    if (rotation == 1 || rotation == 90) {
        angle = 90;
    } else if (rotation == 2 || rotation == 180) {
        angle = 180;
    } else if (rotation == 3 || rotation == 270) {
        angle = 270;
    }
    return angle == 0 ? image : image.transformed(QTransform().rotate(angle));
}

} // namespace

class MeetingVideoRendererDelegate final : public ZOOMSDK::IZoomSDKRendererDelegate
{
public:
    MeetingVideoRendererDelegate(MeetingSDKAdapter *owner, unsigned int userId,
                                 quint64 generation, int intervalMs)
        : m_owner(owner)
        , m_userId(userId)
        , m_generation(generation)
        , m_intervalMs(intervalMs)
    {
    }

    void onRendererBeDestroyed() override {}

    void onRawDataFrameReceived(YUVRawDataI420 *data) override
    {
        const auto now = std::chrono::steady_clock::now();
        const qint64 nowMs = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
        qint64 previousMs = m_lastFrameMs.load(std::memory_order_relaxed);
        if ((previousMs && nowMs - previousMs < m_intervalMs)
            || !m_lastFrameMs.compare_exchange_strong(previousMs, nowMs, std::memory_order_relaxed)) {
            return;
        }

        QImage frame = convertI420Frame(data);
        if (m_owner && !frame.isNull()) {
            if (!m_firstFrameReported.exchange(true)) {
                qInfo() << "[Meeting SDK][Video] First usable participant frame received; size=" << frame.size()
                        << "; identity redacted. Subsequent frames are not logged.";
            }
            m_owner->publishVideoFrame(m_userId, m_generation, frame);
        }
    }

    void onRawDataStatusChanged(RawDataStatus status) override {
        qInfo() << "[Meeting SDK][Video] Raw data status callback:" << static_cast<int>(status)
                << "; identity redacted.";
    }
    void onShareCursorDataReceived(ZoomSDKShareCursorData) override {}

private:
    MeetingSDKAdapter *m_owner = nullptr;
    unsigned int m_userId = 0;
    quint64 m_generation;
    int m_intervalMs;
    std::atomic<qint64> m_lastFrameMs {0};
    std::atomic_bool m_firstFrameReported {false};
};

#endif

MeetingSDKAdapter::MeetingSDKAdapter(QObject *parent)
    : QObject(parent)
{
    m_authProgressTimer.setInterval(5000);
    connect(&m_authProgressTimer, &QTimer::timeout, this, [this]() {
        if (!m_authTimer.isValid()) {
            m_authProgressTimer.stop();
            return;
        }

        const qint64 elapsedMs = m_authTimer.elapsed();
        qInfo().noquote() << "[Meeting SDK][Auth] Attempt" << m_authAttempt
                          << "still waiting for Zoom's callback after" << elapsedMs << "ms.";
        if (elapsedMs >= 30000 && !m_authSlowWarningLogged) {
            m_authSlowWarningLogged = true;
            qWarning() << "[Meeting SDK][Auth] Callback delay exceeded 30 seconds. Check device time, DNS/firewall access to Zoom, and that no other Meeting SDK instance is running.";
        }
    });

#ifdef USE_NATIVE_MEETING_SDK
    m_networkManager = new QNetworkAccessManager(this);
    m_oauthCallbackServer = new QTcpServer(this);
    m_oauthCallbackTimer.setSingleShot(true);
    connect(&m_oauthCallbackTimer, &QTimer::timeout, this, [this]() {
        if (m_oauthCallbackServer) m_oauthCallbackServer->close();
        if (m_oauthRequestPending) {
            m_oauthRequestPending = false;
            clearTransientOAuthTokens();
            setOAuthState(QStringLiteral("Zoom authorization timed out. Start authorization again."),
                          QString(), QString());
        }
    });
    connect(m_oauthCallbackServer, &QTcpServer::newConnection,
            this, &MeetingSDKAdapter::handleOAuthCallbackConnection);
    m_participantRefreshTimer.setInterval(1000);
    connect(&m_participantRefreshTimer, &QTimer::timeout,
            this, &MeetingSDKAdapter::refreshParticipants);
#endif
}

MeetingSDKAdapter::~MeetingSDKAdapter()
{
    shutdown();
}

bool MeetingSDKAdapter::initialize()
{
#ifndef USE_NATIVE_MEETING_SDK
    qWarning() << "[Meeting SDK] Native backend is unavailable on this architecture; the supplied library is ARM64.";
    emit sdkInitialized(false);
    return true;
#else
    if (m_initialized) {
        return true;
    }

    const QByteArray webDomain = qEnvironmentVariable("OPENROOM_ZOOM_WEB_DOMAIN", "https://zoom.us").toUtf8();

    ZOOMSDK::InitParam init;
    init.strWebDomain = webDomain.constData();
    init.strSupportUrl = webDomain.constData();
    init.strBrandingName = "Bigbuddi";
    init.emLanguageID = ZOOMSDK::LANGUAGE_English;
    init.enableLogByDefault = true;
    init.uiLogFileSize = 5;
    init.rawdataOpts.videoRawdataMemoryMode = ZOOMSDK::ZoomSDKRawDataMemoryModeHeap;

    qInfo().noquote() << "[Meeting SDK][Init] Initializing native ARM64 SDK"
                      << "domain=" + QString::fromUtf8(webDomain)
                      << "utc=" + QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
    ZOOMSDK::SDKError error = ZOOMSDK::InitSDK(init);
    if (!succeeded(error)) {
        qCritical() << "[Meeting SDK] InitSDK failed:" << sdkErrorText(error);
        emit sdkInitialized(false);
        return false;
    }
    qInfo() << "[Meeting SDK][Init] InitSDK succeeded.";

    error = ZOOMSDK::CreateAuthService(&m_authService);
    if (!succeeded(error) || !m_authService) {
        qCritical() << "[Meeting SDK] CreateAuthService failed:" << sdkErrorText(error);
        ZOOMSDK::CleanUPSDK();
        emit sdkInitialized(false);
        return false;
    }
    m_authService->SetEvent(this);
    qInfo() << "[Meeting SDK][Init] Authentication service created and callback registered.";

    error = ZOOMSDK::CreateMeetingService(&m_meetingService);
    if (!succeeded(error) || !m_meetingService) {
        qCritical() << "[Meeting SDK] CreateMeetingService failed:" << sdkErrorText(error);
        ZOOMSDK::DestroyAuthService(m_authService);
        m_authService = nullptr;
        ZOOMSDK::CleanUPSDK();
        emit sdkInitialized(false);
        return false;
    }
    m_meetingService->SetEvent(this);
    if (auto *share = m_meetingService->GetMeetingShareController()) {
        share->SetEvent(this);
    }
    m_initialized = true;
    qInfo() << "[Meeting SDK][Init] Meeting service created; SDK is ready for authentication.";
    loadStoredCredentials();
    loadStoredOAuthCredentials();

    const QString jwt = QString::fromUtf8(qgetenv("OPENROOM_MEETING_SDK_JWT")).trimmed();
    if (jwt.isEmpty()) {
        qWarning() << "[Meeting SDK] OPENROOM_MEETING_SDK_JWT is not set; endpoint will wait for credentials.";
        emit sdkInitialized(true);
        return true;
    }

    if (!authenticate(jwt)) {
        emit sdkInitialized(false);
        return false;
    }

    emit sdkInitialized(true);
    return true;
#endif
}

bool MeetingSDKAdapter::authenticate(const QString &jwt)
{
#ifndef USE_NATIVE_MEETING_SDK
    Q_UNUSED(jwt)
    return false;
#else
    if (!m_initialized || !m_authService) {
        qWarning() << "[Meeting SDK] Authentication rejected: SDK is not initialized.";
        return false;
    }

    const quint64 attempt = ++m_authAttempt;
    qInfo().noquote() << "[Meeting SDK][Auth] Attempt" << attempt
                      << "received at" << QDateTime::currentDateTimeUtc().toString(Qt::ISODate)
                      << "(credentials and meeting number are redacted).";

    const QString normalized = jwt.trimmed();
    static const QRegularExpression jwtFormat(
        QStringLiteral("^[A-Za-z0-9_-]+\\.[A-Za-z0-9_-]+\\.[A-Za-z0-9_-]+$"));
    if (normalized.size() < 32 || normalized.size() > 8192
        || !jwtFormat.match(normalized).hasMatch()) {
        qWarning() << "[Meeting SDK] Authentication rejected: invalid JWT format.";
        return false;
    }
    qInfo().noquote() << "[Meeting SDK][Auth] Attempt" << attempt
                      << "passed local JWT structure validation; token length=" << normalized.size() << "characters.";
    logJwtDiagnostics(normalized, attempt);

    if (!m_pendingJwt.isEmpty()) {
        qWarning() << "[Meeting SDK][Auth] Replacing a pending authentication token before its callback completed.";
        m_pendingJwt.fill('\0');
    }
    m_pendingJwt = normalized.toUtf8();

    ZOOMSDK::AuthContext auth;
    auth.jwt_token = m_pendingJwt.constData();
    m_authSlowWarningLogged = false;
    m_authTimer.start();
    m_authProgressTimer.start();
    qInfo().noquote() << "[Meeting SDK][Auth] Attempt" << attempt << "calling SDKAuth; waiting for Zoom's callback.";
    const ZOOMSDK::SDKError error = m_authService->SDKAuth(auth);
    if (!succeeded(error)) {
        qCritical().noquote() << "[Meeting SDK][Auth] Attempt" << attempt
                              << "SDKAuth failed immediately:" << sdkErrorText(error);
        m_pendingJwt.fill('\0');
        m_pendingJwt.clear();
        m_authProgressTimer.stop();
        m_authTimer.invalidate();
        return false;
    }
    qInfo().noquote() << "[Meeting SDK][Auth] Attempt" << attempt
                      << "SDKAuth accepted the request; authentication is asynchronous.";
    return true;
#endif
}

#ifdef USE_NATIVE_MEETING_SDK
bool MeetingSDKAdapter::authenticateWithPublicClientId()
{
    if (!m_initialized || !m_authService || m_oauthClientId.isEmpty()) {
        return false;
    }
    const quint64 attempt = ++m_authAttempt;
    if (!m_pendingPublicAppKey.isEmpty()) m_pendingPublicAppKey.fill('\0');
    m_pendingPublicAppKey = m_oauthClientId.toUtf8();
    ZOOMSDK::AuthContext auth;
    auth.publicAppKey = m_pendingPublicAppKey.constData();
    m_authSlowWarningLogged = false;
    m_authTimer.start();
    m_authProgressTimer.start();
    qInfo().noquote() << "[Meeting SDK][Auth] Attempt" << attempt
                      << "using the Zoom Public Client ID; value is redacted.";
    const ZOOMSDK::SDKError error = m_authService->SDKAuth(auth);
    if (!succeeded(error)) {
        qWarning() << "[Meeting SDK][Auth] Public Client ID authentication failed immediately:"
                   << sdkErrorText(error);
        m_pendingPublicAppKey.fill('\0');
        m_pendingPublicAppKey.clear();
        m_authProgressTimer.stop();
        m_authTimer.invalidate();
        return false;
    }
    return true;
}
#endif

bool MeetingSDKAdapter::saveCredentials(const QString &clientId, const QString &clientSecret)
{
#ifndef USE_NATIVE_MEETING_SDK
    Q_UNUSED(clientId)
    Q_UNUSED(clientSecret)
    return false;
#else
    const QString normalizedClientId = clientId.trimmed();
    if (normalizedClientId.isEmpty() || normalizedClientId.size() > 512
        || clientSecret.isEmpty() || clientSecret.size() > 2048) {
        qWarning() << "[Meeting SDK][Credentials] Save rejected: Client ID or Client Secret is empty or too long.";
        emit credentialsStateChanged(hasStoredCredentials(), QStringLiteral("Enter a valid Client ID and Client Secret"));
        return false;
    }

    auto *job = new QKeychain::WritePasswordJob(QString::fromLatin1(keychainService), this);
    job->setAutoDelete(false);
    job->setKey(QString::fromLatin1(keychainSecretKey));
    job->setTextData(clientSecret);
    QByteArray secretBytes = clientSecret.toUtf8();
    connect(job, &QKeychain::Job::finished, this,
            [this, job, normalizedClientId, secretBytes](QKeychain::Job *) mutable {
        if (job->error() != QKeychain::NoError) {
            qWarning().noquote() << "[Meeting SDK][Credentials] Keyring save failed:"
                                 << job->errorString();
            emit credentialsStateChanged(hasStoredCredentials(),
                QStringLiteral("Could not save to Ubuntu Keyring: %1").arg(job->errorString()));
        } else {
            QSettings settings(QStringLiteral("ZoomLab"), QStringLiteral("OpenRoom"));
            settings.setValue(QString::fromLatin1(settingsClientIdKey), normalizedClientId);
            settings.sync();
            if (!m_clientSecret.isEmpty()) {
                m_clientSecret.fill('\0');
            }
            m_clientId = normalizedClientId;
            m_clientSecret = secretBytes;
            qInfo() << "[Meeting SDK][Credentials] Client ID and Client Secret stored in Ubuntu Keyring; values are redacted.";
            emit credentialsStateChanged(true, QStringLiteral("Meeting SDK credentials saved securely"));
        }
        secretBytes.fill('\0');
        job->deleteLater();
    });
    job->start();
    qInfo() << "[Meeting SDK][Credentials] Saving credentials to Ubuntu Keyring; values are redacted.";
    return true;
#endif
}

bool MeetingSDKAdapter::clearCredentials()
{
#ifndef USE_NATIVE_MEETING_SDK
    return false;
#else
    auto *job = new QKeychain::DeletePasswordJob(QString::fromLatin1(keychainService), this);
    job->setAutoDelete(false);
    job->setKey(QString::fromLatin1(keychainSecretKey));
    connect(job, &QKeychain::Job::finished, this, [this, job](QKeychain::Job *) {
        if (job->error() != QKeychain::NoError && job->error() != QKeychain::EntryNotFound) {
            qWarning().noquote() << "[Meeting SDK][Credentials] Keyring delete failed:"
                                 << job->errorString();
            emit credentialsStateChanged(hasStoredCredentials(),
                QStringLiteral("Could not remove credentials: %1").arg(job->errorString()));
        } else {
            QSettings settings(QStringLiteral("ZoomLab"), QStringLiteral("OpenRoom"));
            settings.remove(QString::fromLatin1(settingsClientIdKey));
            settings.sync();
            m_clientId.clear();
            if (!m_clientSecret.isEmpty()) {
                m_clientSecret.fill('\0');
                m_clientSecret.clear();
            }
            qInfo() << "[Meeting SDK][Credentials] Stored Meeting SDK credentials removed.";
            emit credentialsStateChanged(false, QStringLiteral("Stored Meeting SDK credentials removed"));
        }
        job->deleteLater();
    });
    job->start();
    return true;
#endif
}

bool MeetingSDKAdapter::hasStoredCredentials() const
{
    return !m_clientId.isEmpty() && !m_clientSecret.isEmpty();
}

bool MeetingSDKAdapter::saveOAuthCredentials(const QString &publicClientId)
{
#ifndef USE_NATIVE_MEETING_SDK
    Q_UNUSED(publicClientId)
    return false;
#else
    const QString normalizedClientId = publicClientId.trimmed();
    if (normalizedClientId.isEmpty() || normalizedClientId.size() > 512) {
        setOAuthState(QStringLiteral("Enter a valid Public Client ID"));
        return false;
    }
    // Keep existing device credentials when the visible application name changes.
    QSettings settings(QStringLiteral("ZoomLab"), QStringLiteral("OpenRoom"));
    const bool clientChanged = !m_oauthClientId.isEmpty() && m_oauthClientId != normalizedClientId;
    settings.setValue(QString::fromLatin1(oauthSettingsClientIdKey), normalizedClientId);
    settings.setValue(QStringLiteral("oauth/defaultClientDisabled"), false);
    if (clientChanged) settings.setValue(QStringLiteral("oauth/refreshTokenClientId"), QString());
    settings.sync();
    m_oauthClientId = normalizedClientId;
    if (clientChanged && !m_oauthRefreshToken.isEmpty()) {
        m_oauthRefreshToken.fill('\0');
        m_oauthRefreshToken.clear();
        auto *oldRefreshJob = new QKeychain::DeletePasswordJob(QString::fromLatin1(oauthKeychainService), this);
        oldRefreshJob->setKey(QString::fromLatin1(oauthKeychainRefreshTokenKey));
        oldRefreshJob->start();
    }
    m_oauthAuthorized = !m_oauthRefreshToken.isEmpty();

    // Remove any secret left by the earlier confidential-client experiment.
    auto *legacyJob = new QKeychain::DeletePasswordJob(QString::fromLatin1(oauthKeychainService), this);
    legacyJob->setKey(QString::fromLatin1(oauthLegacyKeychainSecretKey));
    legacyJob->start();
    qInfo() << "[Zoom OAuth] Public Client ID saved; no OAuth client secret is used or stored.";
    setOAuthState(m_oauthAuthorized
                      ? QStringLiteral("Public OAuth authorization is ready")
                      : QStringLiteral("Public Client ID saved. Authorize this device with Zoom PKCE."));
    return true;
#endif
}

bool MeetingSDKAdapter::clearOAuthCredentials()
{
#ifndef USE_NATIVE_MEETING_SDK
    return false;
#else
    m_oauthCallbackTimer.stop();
    if (m_oauthCallbackServer) m_oauthCallbackServer->close();
    m_oauthRequestPending = false;
    m_joinWaitingForOAuth = false;
    clearTransientOAuthTokens();

    auto *legacyJob = new QKeychain::DeletePasswordJob(QString::fromLatin1(oauthKeychainService), this);
    legacyJob->setKey(QString::fromLatin1(oauthLegacyKeychainSecretKey));
    legacyJob->start();

    auto *refreshJob = new QKeychain::DeletePasswordJob(QString::fromLatin1(oauthKeychainService), this);
    refreshJob->setAutoDelete(false);
    refreshJob->setKey(QString::fromLatin1(oauthKeychainRefreshTokenKey));
    connect(refreshJob, &QKeychain::Job::finished, this, [this, refreshJob](QKeychain::Job *) {
        if (refreshJob->error() != QKeychain::NoError && refreshJob->error() != QKeychain::EntryNotFound) {
            setOAuthState(QStringLiteral("Could not remove OAuth authorization: %1")
                              .arg(refreshJob->errorString()));
        } else {
            QSettings settings(QStringLiteral("ZoomLab"), QStringLiteral("OpenRoom"));
            settings.remove(QString::fromLatin1(oauthSettingsClientIdKey));
            settings.remove(QStringLiteral("oauth/refreshTokenClientId"));
            settings.setValue(QStringLiteral("oauth/defaultClientDisabled"), true);
            settings.sync();
            m_oauthClientId.clear();
            if (!m_oauthRefreshToken.isEmpty()) m_oauthRefreshToken.fill('\0');
            m_oauthRefreshToken.clear();
            m_oauthAuthorized = false;
            setOAuthState(QStringLiteral("Stored Public OAuth authorization removed"));
        }
        refreshJob->deleteLater();
    });
    refreshJob->start();
    setOAuthState(QStringLiteral("Removing stored Public OAuth authorization…"));
    return true;
#endif
}

bool MeetingSDKAdapter::startOAuthAuthorization()
{
#ifndef USE_NATIVE_MEETING_SDK
    return false;
#else
    if (!hasStoredOAuthCredentials() || !m_networkManager || m_oauthRequestPending) {
        setOAuthState(hasStoredOAuthCredentials()
                          ? QStringLiteral("An OAuth request is already in progress")
                          : QStringLiteral("Save the Public Client ID before authorizing this device"));
        return false;
    }
    beginOAuthPkceAuthorization();
    return true;
#endif
}

bool MeetingSDKAdapter::hasStoredOAuthCredentials() const
{
#ifdef USE_NATIVE_MEETING_SDK
    return !m_oauthClientId.isEmpty();
#else
    return false;
#endif
}

void MeetingSDKAdapter::cancelOAuthAuthorization(const QString &reason)
{
#ifdef USE_NATIVE_MEETING_SDK
    if (m_oauthVerificationUrl.isEmpty()) return;
    m_oauthCallbackTimer.stop();
    if (m_oauthCallbackServer) m_oauthCallbackServer->close();
    m_oauthRequestPending = false;
    clearTransientOAuthTokens();
    setOAuthState(reason, QString(), QString());
#else
    Q_UNUSED(reason)
#endif
}

#ifdef USE_NATIVE_MEETING_SDK

void MeetingSDKAdapter::setOAuthState(const QString &message)
{
    m_oauthStatus = message;
    emit oauthStateChanged(hasStoredOAuthCredentials(), m_oauthAuthorized,
                           m_oauthStatus, m_oauthVerificationUrl, m_oauthUserCode);
}

void MeetingSDKAdapter::setOAuthState(const QString &message,
                                      const QString &verificationUrl,
                                      const QString &userCode)
{
    m_oauthStatus = message;
    m_oauthVerificationUrl = verificationUrl;
    m_oauthUserCode = userCode;
    emit oauthStateChanged(hasStoredOAuthCredentials(), m_oauthAuthorized,
                           m_oauthStatus, m_oauthVerificationUrl, m_oauthUserCode);
}

void MeetingSDKAdapter::loadStoredOAuthCredentials()
{
    const QSettings settings(QStringLiteral("ZoomLab"), QStringLiteral("OpenRoom"));
    const QString storedClientId = PublicOAuthConfig::clientId(settings);
    if (storedClientId.isEmpty()) {
        setOAuthState(QStringLiteral("No Public Client ID saved"), QString(), QString());
        return;
    }

    m_oauthClientId = storedClientId;
    if (!PublicOAuthConfig::mayLoadRefreshToken(settings, storedClientId)) {
        m_oauthAuthorized = false;
        setOAuthState(QStringLiteral("Public Client ID is included. Authorize this device with Zoom."), QString(), QString());
        return;
    }
    auto *job = new QKeychain::ReadPasswordJob(QString::fromLatin1(oauthKeychainService), this);
    job->setAutoDelete(false);
    job->setKey(QString::fromLatin1(oauthKeychainRefreshTokenKey));
    connect(job, &QKeychain::Job::finished, this, [this, job](QKeychain::Job *) {
        if (job->error() == QKeychain::NoError && !job->textData().isEmpty()) {
            m_oauthRefreshToken = job->textData().toUtf8();
            m_oauthAuthorized = true;
            setOAuthState(QStringLiteral("Public OAuth authorization loaded securely"));
        } else if (job->error() == QKeychain::EntryNotFound) {
            m_oauthAuthorized = false;
            setOAuthState(QStringLiteral("Public Client ID loaded. Authorize this device with Zoom PKCE."));
        } else {
            m_oauthAuthorized = false;
            setOAuthState(QStringLiteral("Could not read OAuth authorization from Ubuntu Keyring: %1")
                              .arg(job->errorString()));
        }
        job->deleteLater();
    });
    job->start();
}

static QByteArray secureRandomBase64Url(int byteCount)
{
    QByteArray randomBytes;
    randomBytes.reserve(byteCount);
    while (randomBytes.size() < byteCount) {
        const quint32 value = QRandomGenerator::system()->generate();
        randomBytes.append(reinterpret_cast<const char *>(&value), sizeof(value));
    }
    randomBytes.truncate(byteCount);
    return randomBytes.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
}

void MeetingSDKAdapter::beginOAuthPkceAuthorization()
{
    if (!m_oauthCallbackServer || !m_networkManager) return;
    m_oauthCallbackServer->close();
    if (!m_oauthCallbackServer->listen(QHostAddress::LocalHost, 0)) {
        setOAuthState(QStringLiteral("Could not start the secure local OAuth callback: %1")
                          .arg(m_oauthCallbackServer->errorString()),
                      QString(), QString());
        return;
    }

    m_oauthCodeVerifier = secureRandomBase64Url(64);
    m_oauthStateToken = secureRandomBase64Url(32);
    const QByteArray challenge = QCryptographicHash::hash(m_oauthCodeVerifier, QCryptographicHash::Sha256)
                                     .toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
    m_oauthRedirectUri = QStringLiteral("http://127.0.0.1:%1/callback")
                             .arg(m_oauthCallbackServer->serverPort());

    QUrl url(QString::fromLatin1(zoomOAuthBaseUrl) + QStringLiteral("/oauth/authorize"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("response_type"), QStringLiteral("code"));
    query.addQueryItem(QStringLiteral("client_id"), m_oauthClientId);
    query.addQueryItem(QStringLiteral("redirect_uri"), m_oauthRedirectUri);
    query.addQueryItem(QStringLiteral("code_challenge"), QString::fromLatin1(challenge));
    query.addQueryItem(QStringLiteral("code_challenge_method"), QStringLiteral("S256"));
    query.addQueryItem(QStringLiteral("state"), QString::fromLatin1(m_oauthStateToken));
    url.setQuery(query);
    m_oauthRequestPending = true;
    setOAuthState(QStringLiteral("Sign in to Zoom in Firefox or your default browser and choose Allow."),
                  url.toString(QUrl::FullyEncoded), QString());
    m_oauthCallbackTimer.start(300000);
    if (!BrowserLauncher::launch(url)) {
        cancelOAuthAuthorization(QStringLiteral("Could not open Firefox or the default browser. Install Firefox or configure a default browser, then try again."));
    }
}

void MeetingSDKAdapter::handleOAuthCallbackConnection()
{
    while (m_oauthCallbackServer && m_oauthCallbackServer->hasPendingConnections()) {
        QTcpSocket *socket = m_oauthCallbackServer->nextPendingConnection();
        connect(socket, &QTcpSocket::readyRead, this, [this, socket]() {
            QByteArray requestData = socket->property("oauthRequestData").toByteArray();
            requestData += socket->readAll();
            if (requestData.size() > 16384) {
                socket->disconnectFromHost();
                return;
            }
            socket->setProperty("oauthRequestData", requestData);
            if (!requestData.contains("\r\n\r\n")) return;

            const QList<QByteArray> requestParts = requestData.left(requestData.indexOf("\r\n")).split(' ');
            const bool validRequest = requestParts.size() >= 2 && requestParts.at(0) == "GET";
            const QUrl callbackUrl(validRequest
                ? QStringLiteral("http://127.0.0.1") + QString::fromUtf8(requestParts.at(1))
                : QString());
            const QUrlQuery callbackQuery(callbackUrl);
            const QString returnedState = callbackQuery.queryItemValue(QStringLiteral("state"));
            const QString code = callbackQuery.queryItemValue(QStringLiteral("code"));
            const QString oauthError = callbackQuery.queryItemValue(QStringLiteral("error"));
            const bool stateMatches = !m_oauthStateToken.isEmpty()
                && returnedState.toUtf8() == m_oauthStateToken;
            const bool success = validRequest && callbackUrl.path() == QStringLiteral("/callback")
                && stateMatches && !code.isEmpty() && oauthError.isEmpty();
            const QByteArray page = success
                ? QByteArrayLiteral("<html><body><h2>Zoom authorization complete</h2><p>You can close this window and return to Bigbuddi.</p></body></html>")
                : QByteArrayLiteral("<html><body><h2>Zoom authorization failed</h2><p>Return to Bigbuddi and try again.</p></body></html>");
            socket->write("HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nConnection: close\r\nContent-Length: "
                          + QByteArray::number(page.size()) + "\r\n\r\n" + page);
            socket->disconnectFromHost();
            m_oauthCallbackServer->close();
            m_oauthCallbackTimer.stop();

            if (!success) {
                m_oauthRequestPending = false;
                const QString detail = !oauthError.isEmpty() ? oauthError
                    : stateMatches ? QStringLiteral("missing authorization code")
                                   : QStringLiteral("state validation failed");
                clearTransientOAuthTokens();
                setOAuthState(QStringLiteral("Zoom authorization failed: %1").arg(detail),
                              QString(), QString());
                return;
            }
            exchangeOAuthAuthorizationCode(code);
        });
        connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
    }
}

void MeetingSDKAdapter::exchangeOAuthAuthorizationCode(const QString &code)
{
    QUrlQuery body;
    body.addQueryItem(QStringLiteral("grant_type"), QStringLiteral("authorization_code"));
    body.addQueryItem(QStringLiteral("client_id"), m_oauthClientId);
    body.addQueryItem(QStringLiteral("code"), code);
    body.addQueryItem(QStringLiteral("redirect_uri"), m_oauthRedirectUri);
    body.addQueryItem(QStringLiteral("code_verifier"), QString::fromLatin1(m_oauthCodeVerifier));
    QNetworkRequest request {QUrl(QString::fromLatin1(zoomOAuthBaseUrl) + QStringLiteral("/oauth/token"))};
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));
    request.setRawHeader("Accept", "application/json");
    setOAuthState(QStringLiteral("Completing secure Zoom authorization…"), QString(), QString());
    auto *reply = m_networkManager->post(request, body.query(QUrl::FullyEncoded).toUtf8());
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        m_oauthRequestPending = false;
        handleOAuthTokenReply(reply, false);
    });
}

void MeetingSDKAdapter::refreshOAuthAccessToken()
{
    if (m_oauthRefreshToken.isEmpty() || m_oauthRequestPending) {
        if (m_joinWaitingForOAuth) {
            m_joinWaitingForOAuth = false;
            submitPendingJoin();
        }
        return;
    }
    QUrlQuery body;
    body.addQueryItem(QStringLiteral("grant_type"), QStringLiteral("refresh_token"));
    body.addQueryItem(QStringLiteral("refresh_token"), QString::fromUtf8(m_oauthRefreshToken));
    body.addQueryItem(QStringLiteral("client_id"), m_oauthClientId);
    QNetworkRequest request {QUrl(QString::fromLatin1(zoomOAuthBaseUrl) + QStringLiteral("/oauth/token"))};
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));
    request.setRawHeader("Accept", "application/json");
    m_oauthRequestPending = true;
    setOAuthState(QStringLiteral("Refreshing Zoom authorization…"));
    auto *reply = m_networkManager->post(request, body.query(QUrl::FullyEncoded).toUtf8());
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        m_oauthRequestPending = false;
        handleOAuthTokenReply(reply, true);
    });
}

void MeetingSDKAdapter::handleOAuthTokenReply(QNetworkReply *reply, bool refreshGrant)
{
    const QJsonObject object = QJsonDocument::fromJson(reply->readAll()).object();
    const QByteArray accessToken = object.value(QStringLiteral("access_token")).toString().toUtf8();
    if (reply->error() != QNetworkReply::NoError || accessToken.isEmpty()) {
        const QString detail = object.value(QStringLiteral("reason")).toString(
            object.value(QStringLiteral("error")).toString(reply->errorString()));
        if (refreshGrant) {
            m_oauthAuthorized = false;
            setOAuthState(QStringLiteral("OAuth authorization expired. Authorize this device again: %1").arg(detail));
        } else {
            if (!m_oauthCodeVerifier.isEmpty()) m_oauthCodeVerifier.fill('\0');
            if (!m_oauthStateToken.isEmpty()) m_oauthStateToken.fill('\0');
            m_oauthCodeVerifier.clear();
            m_oauthStateToken.clear();
            m_oauthRedirectUri.clear();
            setOAuthState(QStringLiteral("Zoom authorization failed: %1").arg(detail));
        }
        reply->deleteLater();
        if (m_joinWaitingForOAuth) {
            m_joinWaitingForOAuth = false;
            submitPendingJoin();
        }
        return;
    }
    if (!m_oauthAccessToken.isEmpty()) m_oauthAccessToken.fill('\0');
    m_oauthAccessToken = accessToken;
    m_oauthAccessTokenExpiresAt = QDateTime::currentSecsSinceEpoch()
        + qMax(60, object.value(QStringLiteral("expires_in")).toInt(3600));
    const QByteArray refreshToken = object.value(QStringLiteral("refresh_token")).toString().toUtf8();
    if (!refreshToken.isEmpty()) saveOAuthRefreshToken(refreshToken);
    m_oauthAuthorized = true;
    m_oauthCallbackTimer.stop();
    if (m_oauthCallbackServer) m_oauthCallbackServer->close();
    if (!m_oauthCodeVerifier.isEmpty()) m_oauthCodeVerifier.fill('\0');
    if (!m_oauthStateToken.isEmpty()) m_oauthStateToken.fill('\0');
    m_oauthCodeVerifier.clear();
    m_oauthStateToken.clear();
    m_oauthRedirectUri.clear();
    setOAuthState(QStringLiteral("Public OAuth is authorized and ready"), QString(), QString());
    reply->deleteLater();
    if (m_joinWaitingForOAuth) requestLocalRecordingJoinToken();
}

void MeetingSDKAdapter::saveOAuthRefreshToken(const QByteArray &refreshToken)
{
    auto *job = new QKeychain::WritePasswordJob(QString::fromLatin1(oauthKeychainService), this);
    job->setAutoDelete(false);
    job->setKey(QString::fromLatin1(oauthKeychainRefreshTokenKey));
    job->setTextData(QString::fromUtf8(refreshToken));
    QByteArray tokenCopy = refreshToken;
    connect(job, &QKeychain::Job::finished, this, [this, job, tokenCopy, clientId = m_oauthClientId](QKeychain::Job *) mutable {
        if (job->error() == QKeychain::NoError) {
            QSettings settings(QStringLiteral("ZoomLab"), QStringLiteral("OpenRoom"));
            settings.setValue(QStringLiteral("oauth/refreshTokenClientId"), clientId);
            settings.sync();
            if (m_oauthClientId == clientId) {
                if (!m_oauthRefreshToken.isEmpty()) m_oauthRefreshToken.fill('\0');
                m_oauthRefreshToken = tokenCopy;
            }
            qInfo() << "[Zoom OAuth] Rotated refresh token saved in Ubuntu Keyring; value is redacted.";
        } else {
            qWarning().noquote() << "[Zoom OAuth] Could not save refresh token:" << job->errorString();
            setOAuthState(QStringLiteral("Authorized, but the refresh token could not be saved: %1")
                              .arg(job->errorString()));
        }
        tokenCopy.fill('\0');
        job->deleteLater();
    });
    job->start();
}

void MeetingSDKAdapter::continuePendingJoinWithOAuth()
{
#ifdef USE_RTMS_SDK
    if (qEnvironmentVariable("OPENROOM_VIDEO_SOURCE") == QStringLiteral("rtms")) {
        // RTMS authorization is separate. Never request a local-recording token for display.
        m_pendingAppPrivilegeToken.clear();
        submitPendingJoin();
        return;
    }
#endif
    if (!hasStoredOAuthCredentials()) {
        submitPendingJoin();
        return;
    }
    if (m_oauthRequestPending) {
        setOAuthState(QStringLiteral("OAuth authorization is busy; joining normally this time"));
        submitPendingJoin();
        return;
    }
    m_joinWaitingForOAuth = true;
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    if (!m_oauthAccessToken.isEmpty() && m_oauthAccessTokenExpiresAt > now + 30) {
        requestLocalRecordingJoinToken();
    } else if (!m_oauthRefreshToken.isEmpty()) {
        refreshOAuthAccessToken();
    } else {
        m_joinWaitingForOAuth = false;
        setOAuthState(QStringLiteral("Authorize OAuth to join with automatic recording permission"));
        submitPendingJoin();
    }
}

void MeetingSDKAdapter::requestLocalRecordingJoinToken()
{
    if (!m_joinWaitingForOAuth || m_oauthAccessToken.isEmpty() || m_oauthRequestPending) return;
    const QString encodedMeeting = QString::fromLatin1(QUrl::toPercentEncoding(m_pendingMeetingId));
    QNetworkRequest request {QUrl(QString::fromLatin1(zoomApiBaseUrl)
                                  + QStringLiteral("/v2/meetings/") + encodedMeeting
                                  + QStringLiteral("/jointoken/local_recording"))};
    request.setRawHeader("Accept", "application/json");
    request.setRawHeader("Authorization", "Bearer " + m_oauthAccessToken);
    m_oauthRequestPending = true;
    setOAuthState(QStringLiteral("Requesting local-recording permission for this meeting…"));
    auto *reply = m_networkManager->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        m_oauthRequestPending = false;
        const QJsonObject object = QJsonDocument::fromJson(reply->readAll()).object();
        QByteArray token = object.value(QStringLiteral("token")).toString().toUtf8();
        if (token.isEmpty()) token = object.value(QStringLiteral("join_token")).toString().toUtf8();
        if (token.isEmpty()) token = object.value(QStringLiteral("local_recording_token")).toString().toUtf8();
        if (reply->error() == QNetworkReply::NoError && !token.isEmpty()) {
            if (!m_pendingAppPrivilegeToken.isEmpty()) m_pendingAppPrivilegeToken.fill('\0');
            m_pendingAppPrivilegeToken = token;
            setOAuthState(QStringLiteral("Local-recording join permission acquired"));
            qInfo() << "[Zoom OAuth] Local-recording join token acquired; value is redacted.";
        } else {
            const QString detail = object.value(QStringLiteral("message")).toString(
                object.value(QStringLiteral("reason")).toString(reply->errorString()));
            setOAuthState(QStringLiteral("Could not get automatic recording permission; joining normally: %1")
                              .arg(detail));
        }
        token.fill('\0');
        reply->deleteLater();
        m_joinWaitingForOAuth = false;
        submitPendingJoin();
    });
}

void MeetingSDKAdapter::clearTransientOAuthTokens()
{
    for (QByteArray *value : {&m_oauthAccessToken, &m_oauthCodeVerifier,
                              &m_oauthStateToken, &m_pendingAppPrivilegeToken}) {
        if (!value->isEmpty()) value->fill('\0');
        value->clear();
    }
    m_oauthAccessTokenExpiresAt = 0;
    m_oauthVerificationUrl.clear();
    m_oauthUserCode.clear();
    m_oauthRedirectUri.clear();
}

void MeetingSDKAdapter::loadStoredCredentials()
{
    if (m_credentialsLoading) {
        return;
    }
    m_credentialsLoading = true;
    const QString storedClientId = QSettings(QStringLiteral("ZoomLab"), QStringLiteral("OpenRoom")).value(QString::fromLatin1(settingsClientIdKey)).toString().trimmed();
    if (storedClientId.isEmpty()) {
        m_credentialsLoading = false;
        emit credentialsStateChanged(false, QStringLiteral("No Meeting SDK credentials saved"));
        return;
    }

    auto *job = new QKeychain::ReadPasswordJob(QString::fromLatin1(keychainService), this);
    job->setAutoDelete(false);
    job->setKey(QString::fromLatin1(keychainSecretKey));
    connect(job, &QKeychain::Job::finished, this, [this, job, storedClientId](QKeychain::Job *) {
        m_credentialsLoading = false;
        if (job->error() == QKeychain::NoError && !job->textData().isEmpty()) {
            if (!m_clientSecret.isEmpty()) {
                m_clientSecret.fill('\0');
            }
            m_clientId = storedClientId;
            m_clientSecret = job->textData().toUtf8();
            qInfo() << "[Meeting SDK][Credentials] Loaded stored credentials from Ubuntu Keyring; values are redacted.";
            emit credentialsStateChanged(true, QStringLiteral("Meeting SDK credentials loaded securely"));
        } else if (job->error() == QKeychain::EntryNotFound) {
            qInfo() << "[Meeting SDK][Credentials] No Client Secret exists in Ubuntu Keyring.";
            emit credentialsStateChanged(false, QStringLiteral("No Meeting SDK credentials saved"));
        } else {
            qWarning().noquote() << "[Meeting SDK][Credentials] Keyring read failed:"
                                 << job->errorString();
            emit credentialsStateChanged(false,
                QStringLiteral("Could not read Ubuntu Keyring: %1").arg(job->errorString()));
        }
        job->deleteLater();
    });
    job->start();
}

QString MeetingSDKAdapter::generateMeetingJwt(const QString &meetingId) const
{
    if (!hasStoredCredentials()) {
        return {};
    }

    const qint64 issuedAt = QDateTime::currentSecsSinceEpoch() - 30;
    const qint64 expiresAt = issuedAt + 3600;
    const QJsonObject header {
        { QStringLiteral("alg"), QStringLiteral("HS256") },
        { QStringLiteral("typ"), QStringLiteral("JWT") }
    };
    const QJsonObject payload {
        { QStringLiteral("appKey"), m_clientId },
        { QStringLiteral("mn"), meetingId },
        { QStringLiteral("role"), 0 },
        { QStringLiteral("iat"), issuedAt },
        { QStringLiteral("exp"), expiresAt },
        { QStringLiteral("tokenExp"), expiresAt }
    };

    const QByteArray encodedHeader = base64Url(QJsonDocument(header).toJson(QJsonDocument::Compact));
    const QByteArray encodedPayload = base64Url(QJsonDocument(payload).toJson(QJsonDocument::Compact));
    const QByteArray signingInput = encodedHeader + '.' + encodedPayload;
    QByteArray signature = QMessageAuthenticationCode::hash(
        signingInput, m_clientSecret, QCryptographicHash::Sha256);
    const QByteArray token = signingInput + '.' + base64Url(signature);
    signature.fill('\0');
    qInfo() << "[Meeting SDK][Auth] Generated a one-hour meeting-bound JWT in memory; token and claims are redacted.";
    return QString::fromLatin1(token);
}

#endif

void MeetingSDKAdapter::shutdown()
{
#ifdef USE_NATIVE_MEETING_SDK
    m_oauthCallbackTimer.stop();
    if (m_oauthCallbackServer) m_oauthCallbackServer->close();
    m_oauthRequestPending = false;
    m_joinWaitingForOAuth = false;
    clearTransientOAuthTokens();
    if (!m_initialized) {
        // Continue below so credentials already loaded from the keyring are wiped.
    } else {
        clearMeetingData();
        if (m_meetingService) {
            if (auto *recording = m_meetingService->GetMeetingRecordingController()) {
                recording->SetEvent(nullptr);
            }
            if (auto *share = m_meetingService->GetMeetingShareController()) {
                share->SetEvent(nullptr);
            }
            m_meetingService->SetEvent(nullptr);
            ZOOMSDK::DestroyMeetingService(m_meetingService);
            m_meetingService = nullptr;
        }
        if (m_authService) {
            m_authService->SetEvent(nullptr);
            ZOOMSDK::DestroyAuthService(m_authService);
            m_authService = nullptr;
        }
        ZOOMSDK::CleanUPSDK();
    }
#endif
    m_initialized = false;
    m_authenticated = false;
    m_inMeeting = false;
    m_authProgressTimer.stop();
    m_authTimer.invalidate();
    m_authSlowWarningLogged = false;
    if (!m_pendingJwt.isEmpty()) {
        m_pendingJwt.fill('\0');
        m_pendingJwt.clear();
    }
#ifdef USE_NATIVE_MEETING_SDK
    if (!m_pendingPublicAppKey.isEmpty()) {
        m_pendingPublicAppKey.fill('\0');
        m_pendingPublicAppKey.clear();
    }
#endif
    if (!m_clientSecret.isEmpty()) {
        m_clientSecret.fill('\0');
        m_clientSecret.clear();
    }
    m_clientId.clear();
#ifdef USE_NATIVE_MEETING_SDK
    if (!m_oauthRefreshToken.isEmpty()) m_oauthRefreshToken.fill('\0');
    m_oauthRefreshToken.clear();
    m_oauthClientId.clear();
    m_oauthAuthorized = false;
#endif
}

bool MeetingSDKAdapter::pairWithActivationCode(const QString &)
{
    emit pairResult(false, {}, QStringLiteral("Meeting SDK endpoints authenticate with a short-lived SDK JWT, not a Zoom Rooms activation code"));
    return false;
}

bool MeetingSDKAdapter::unpairRoom()
{
    emit roomUnpaired(QStringLiteral("Meeting SDK endpoint has no Zoom Rooms pairing"));
    return false;
}

bool MeetingSDKAdapter::startInstantMeeting()
{
    qWarning() << "[Meeting SDK] Starting a meeting requires a host ZAK flow and is not enabled yet.";
    return false;
}

bool MeetingSDKAdapter::joinMeeting(const QString &meetingId, const QString &passcode)
{
    qInfo() << "[Meeting SDK][Join] Requested; initialized=" << m_initialized
            << "authenticated=" << m_authenticated << "inMeeting=" << m_inMeeting;
#ifndef USE_NATIVE_MEETING_SDK
    Q_UNUSED(meetingId)
    Q_UNUSED(passcode)
    return false;
#else
    if (!m_initialized || !m_meetingService || m_inMeeting) {
        qWarning() << "[Meeting SDK] Join rejected: SDK is unavailable or already in a meeting.";
        return false;
    }
    if (m_joinWaitingForOAuth) {
        qWarning() << "[Meeting SDK][Join] Join rejected: a recording-permission request is already pending.";
        return false;
    }

    QString normalized = meetingId;
    normalized.remove(QRegularExpression(QStringLiteral("[\\s-]")));
    bool numberOk = false;
    normalized.toULongLong(&numberOk);
    if (!numberOk || !QRegularExpression(QStringLiteral("^\\d{9,11}$")).match(normalized).hasMatch()) {
        qWarning() << "[Meeting SDK] Join rejected: invalid meeting number.";
        return false;
    }

#ifdef USE_WEB_MEETING_GALLERY
    emit meetingToolError({});
    QString signature = generateMeetingJwt(normalized);
    if (signature.isEmpty()) {
        emit meetingToolError(QStringLiteral("Save a Meeting SDK Client ID and Client Secret in Account settings to use the web gallery."));
        return false;
    }
    const QJsonObject session {
        {QStringLiteral("meetingNumber"), normalized},
        {QStringLiteral("passWord"), passcode},
        {QStringLiteral("signature"), signature},
        {QStringLiteral("userName"), qEnvironmentVariable("OPENROOM_DISPLAY_NAME", "Bigbuddi")}
    };
    const bool opened = BrowserLauncher::instance()->openWebMeeting(session);
    signature.fill(QChar());
    if (!opened) {
        emit meetingToolError(QStringLiteral("Close any existing web meeting window and check that the Web Meeting SDK helper is installed."));
    }
    return opened;
#else

    m_pendingMeetingId = normalized;
    m_pendingPasscode = passcode;

    if (!m_authenticated) {
        m_joinAfterAuthentication = true;
        if (m_authTimer.isValid()) {
            qInfo() << "[Meeting SDK][Join] Authentication is already pending; updated the queued meeting join.";
            emit meetingStatusChanged(QStringLiteral("AUTHENTICATING"), m_pendingMeetingId, {});
            return true;
        }
        if (!hasStoredOAuthCredentials() && !hasStoredCredentials()) {
            m_joinAfterAuthentication = false;
            qWarning() << "[Meeting SDK][Join] No Public Client ID or Meeting SDK credentials are available.";
            emit credentialsStateChanged(false, QStringLiteral("Save a Public Client ID or Meeting SDK credentials before joining"));
            return false;
        }

        bool accepted = false;
        if (hasStoredOAuthCredentials()) {
            accepted = authenticateWithPublicClientId();
        } else {
            QString jwt = generateMeetingJwt(m_pendingMeetingId);
            accepted = !jwt.isEmpty() && authenticate(jwt);
            jwt.fill(QChar());
        }
        if (!accepted) {
            m_joinAfterAuthentication = false;
            m_pendingPasscode.clear();
            qWarning() << "[Meeting SDK][Join] SDK authentication could not be submitted.";
            return false;
        }
        qInfo() << "[Meeting SDK][Join] Meeting join queued until SDK authentication succeeds.";
        emit meetingStatusChanged(QStringLiteral("AUTHENTICATING"), m_pendingMeetingId, {});
        return true;
    }

    continuePendingJoinWithOAuth();
    return true;
#endif
#endif
}

#ifdef USE_NATIVE_MEETING_SDK

bool MeetingSDKAdapter::submitPendingJoin()
{
    bool numberOk = false;
    const quint64 meetingNumber = m_pendingMeetingId.toULongLong(&numberOk);
    if (!numberOk || meetingNumber == 0 || !m_authenticated || !m_meetingService) {
        qWarning() << "[Meeting SDK][Join] Pending join cannot be submitted because its state is incomplete.";
        return false;
    }

    const QByteArray displayName = qEnvironmentVariable("OPENROOM_DISPLAY_NAME", "Bigbuddi").toUtf8();
    const QByteArray passcodeUtf8 = m_pendingPasscode.toUtf8();

    ZOOMSDK::JoinParam join;
    join.userType = ZOOMSDK::SDK_UT_WITHOUT_LOGIN;
    auto &anonymous = join.param.withoutloginuserJoin;
    anonymous.meetingNumber = meetingNumber;
    anonymous.userName = displayName.constData();
    anonymous.psw = passcodeUtf8.constData();
    anonymous.isVideoOff = m_videoMuted;
    anonymous.isAudioOff = m_audioMuted;
    if (!m_pendingAppPrivilegeToken.isEmpty()) {
        anonymous.app_privilege_token = m_pendingAppPrivilegeToken.constData();
    }

    const ZOOMSDK::SDKError error = m_meetingService->Join(join);
    qInfo().noquote() << "[Meeting SDK][Join] Join() immediate return:" << sdkErrorText(error)
                      << "[code" << static_cast<int>(error) << "]";
    if (!succeeded(error)) {
        qWarning() << "[Meeting SDK][Join] Join failed:" << sdkErrorText(error);
        m_pendingPasscode.clear();
        if (!m_pendingAppPrivilegeToken.isEmpty()) {
            m_pendingAppPrivilegeToken.fill('\0');
            m_pendingAppPrivilegeToken.clear();
        }
        return false;
    }
    qInfo() << "[Meeting SDK][Join] Authenticated join request accepted; meeting number and passcode are redacted.";
    emit meetingStatusChanged(QStringLiteral("CONNECTING"), m_pendingMeetingId, {});
    return true;
}

void MeetingSDKAdapter::updateVideoQuality()
{
    quint64 busy = 0;
    quint64 total = 0;
    if (readCpuTimes(busy, total)) {
        if (m_lastCpuTotal && total > m_lastCpuTotal && busy >= m_lastCpuBusy) {
            const double load = 100.0 * (busy - m_lastCpuBusy) / (total - m_lastCpuTotal);
            const int requestedTier = load >= 85 ? 2 : load >= 65 ? 1 : 0;
            const int recoveryThreshold = m_videoQualityTier == 2 ? 70 : 50;
            m_videoQualityPressure = requestedTier > m_videoQualityTier ? m_videoQualityPressure + 1 : 0;
            m_videoQualityRecovery = m_videoQualityTier > 0 && load < recoveryThreshold
                ? m_videoQualityRecovery + 1 : 0;

            if (m_videoQualityPressure >= 2 || m_videoQualityRecovery >= 10) {
                m_videoQualityTier = m_videoQualityPressure >= 2 ? requestedTier : m_videoQualityTier - 1;
                m_videoQualityPressure = m_videoQualityRecovery = 0;
                m_cameraFrameRateApplied = false;
                // Request each resolution before subscribing, including when changing tiers.
                clearVideoRenderers();
                qInfo() << "[Meeting SDK][Video] Load-based quality tier" << m_videoQualityTier
                        << "at" << qRound(load) << "percent CPU use.";
            }
        }
        m_lastCpuBusy = busy;
        m_lastCpuTotal = total;
    }

    if (!m_cameraFrameRateApplied) applyCameraFrameRate();
}

void MeetingSDKAdapter::applyCameraFrameRate()
{
    auto *camera = m_meetingService->GetMeetingVideoController();
    if (!camera) return;

    ZOOMSDK::SDKVideoPreferenceSetting preference;
    preference.mode = ZOOMSDK::SDKVideoPreferenceMode_Custom;
    preference.minimumFrameRate = 5;
    preference.maximumFrameRate = videoQuality[m_videoQualityTier].cameraFps;
    if (QThread::idealThreadCount() <= 4) {
        preference.maximumFrameRate = qMin(15u, preference.maximumFrameRate);
    }
    const auto result = camera->SetVideoQualityPreference(preference);
    m_cameraFrameRateApplied = true;
    if (!succeeded(result)) {
        qWarning() << "[Meeting SDK][Video] Camera frame-rate preference was rejected:" << sdkErrorText(result);
    }
}

void MeetingSDKAdapter::refreshParticipants()
{
    if (!m_inMeeting || !m_meetingService) {
        return;
    }

    refreshMeetingTools();
    updateVideoQuality();
    auto *controller = m_meetingService->GetMeetingParticipantsController();
    auto *participantIds = controller ? controller->GetParticipantsList() : nullptr;
    if (!controller || !participantIds) {
        return;
    }

    QVariantList participants;
    QList<unsigned int> videoUserIds;
    int maximumVideoFeeds = videoQuality[m_videoQualityTier].maximumFeeds;
    if (QThread::idealThreadCount() <= 4) maximumVideoFeeds = qMin(maximumVideoFeeds, 6);

    for (int index = 0; index < participantIds->GetCount(); ++index) {
        const unsigned int userId = participantIds->GetItem(index);
        auto *user = controller->GetUserByUserID(userId);
        if (!user || userId == 0 || user->IsInWaitingRoom()) {
            continue;
        }

        QString role;
        switch (user->GetUserRole()) {
        case ZOOMSDK::USERROLE_HOST: role = QStringLiteral("Host"); break;
        case ZOOMSDK::USERROLE_COHOST: role = QStringLiteral("Co-host"); break;
        case ZOOMSDK::USERROLE_PANELIST: role = QStringLiteral("Panelist"); break;
        case ZOOMSDK::USERROLE_BREAKOUTROOM_MODERATOR: role = QStringLiteral("Moderator"); break;
        case ZOOMSDK::USERROLE_ATTENDEE: role = QStringLiteral("Attendee"); break;
        default: break;
        }

        const bool videoOn = user->IsVideoOn();
        QVariantMap participant;
        participant.insert(QStringLiteral("userId"), QString::number(userId));
        participant.insert(QStringLiteral("name"), fromZoomString(user->GetUserName()));
        participant.insert(QStringLiteral("role"), role);
        participant.insert(QStringLiteral("isSelf"), user->IsMySelf());
        participant.insert(QStringLiteral("isHost"), user->IsHost());
        participant.insert(QStringLiteral("micOn"), !user->IsAudioMuted());
        participant.insert(QStringLiteral("videoOn"), videoOn);
        participant.insert(QStringLiteral("talking"), user->IsTalking());
        participants.append(participant);

        if (videoOn && videoUserIds.size() < maximumVideoFeeds) {
            videoUserIds.append(userId);
        }
    }

    syncVideoRenderers(videoUserIds);
    for (auto &entry : participants) {
        auto participant = entry.toMap();
        const auto userId = participant.value(QStringLiteral("userId")).toUInt();
        participant.insert(QStringLiteral("videoSubscribed"), m_videoRenderers.contains(userId));
        participant.insert(QStringLiteral("videoPollInterval"), qMax(120, videoQuality[m_videoQualityTier].frameIntervalMs));
        entry = participant;
    }
    if (participants != m_lastParticipants) {
        if (participants.size() != m_lastParticipants.size()) {
            qInfo() << "[Meeting SDK][Participants] Visible participant count=" << participants.size()
                    << "active video feeds=" << m_videoRenderers.size();
        }
        m_lastParticipants = participants;
        emit participantsChanged(m_lastParticipants);
    }
}

void MeetingSDKAdapter::syncVideoRenderers(const QList<unsigned int> &videoUserIds)
{
#ifdef USE_RTMS_SDK
    if (qEnvironmentVariable("OPENROOM_VIDEO_SOURCE") == QStringLiteral("rtms")) {
        clearVideoRenderers();
        return;
    }
#endif
    const QList<unsigned int> current = m_videoRenderers.keys();
    for (unsigned int userId : current) {
        if (!videoUserIds.contains(userId)) {
            removeVideoRenderer(userId);
        }
    }

    if (videoUserIds.isEmpty()) {
        return;
    }
    if (!ensureParticipantVideoStarted()) {
        return;
    }

    for (unsigned int userId : videoUserIds) {
        if (m_videoRenderers.contains(userId)) {
            continue;
        }

        const auto quality = videoQuality[m_videoQualityTier];
        const quint64 generation = ++m_videoRendererGeneration;
        auto *delegate = new MeetingVideoRendererDelegate(this, userId, generation, quality.frameIntervalMs);
        ZOOMSDK::IZoomSDKRenderer *renderer = nullptr;
        ZOOMSDK::SDKError error = ZOOMSDK::createRenderer(&renderer, delegate);
        if (!succeeded(error) || !renderer) {
            qWarning() << "[Meeting SDK][Video] Could not create a participant video renderer:"
                       << sdkErrorText(error);
            delete delegate;
            continue;
        }

        error = renderer->setRawDataResolution(quality.resolution);
        if (!succeeded(error)) {
            qWarning() << "[Meeting SDK][Video] Could not set requested resolution; using the SDK default:"
                       << sdkErrorText(error);
        }

        error = renderer->subscribe(userId, ZOOMSDK::RAW_DATA_TYPE_VIDEO);
        if (!succeeded(error)) {
            qWarning() << "[Meeting SDK][Video] Could not subscribe to a participant feed:"
                       << sdkErrorText(error);
            ZOOMSDK::destroyRenderer(renderer);
            delete delegate;
            continue;
        }

        m_videoRenderers.insert(userId, VideoRendererHandle{renderer, delegate, generation});
        qInfo() << "[Meeting SDK][Video] Participant video subscription active; user identity is redacted.";
    }
}

void MeetingSDKAdapter::setParticipantVideoStatus(const QString &message)
{
    if (m_participantVideoStatus == message) {
        return;
    }
    m_participantVideoStatus = message;
    if (!message.isEmpty()) {
        qWarning().noquote() << "[Meeting SDK][Video]" << message;
    }
    emit participantVideoStatusChanged(message);
}

bool MeetingSDKAdapter::ensureParticipantVideoStarted()
{
#ifdef USE_RTMS_SDK
    if (qEnvironmentVariable("OPENROOM_VIDEO_SOURCE") == QStringLiteral("rtms")) return false;
#endif
    if (m_rawVideoStarted) {
        return true;
    }
    if (!m_inMeeting || !m_meetingService) {
        return false;
    }
    // Retry after a host grants permission, without repeatedly starting a
    // recording session or spamming the log while permission is denied.
    if (m_rawVideoRetryTimer.isValid() && m_rawVideoRetryTimer.elapsed() < 5000) {
        return false;
    }
    m_rawVideoRetryTimer.start();
    auto *recording = m_meetingService->GetMeetingRecordingController();
    if (!recording) {
        setParticipantVideoStatus(QStringLiteral("Participant video is waiting for Zoom's recording controller."));
        return false;
    }
    const auto permission = recording->CanStartRawRecording();
    if (!succeeded(permission)) {
        const QString detail = permission == ZOOMSDK::SDKERR_NO_PERMISSION
            ? QStringLiteral("Ask the host to allow Bigbuddi to record to computer so this Linux screen can display participant video.")
            : QStringLiteral("Zoom raw video is not ready: %1 (code %2).")
                .arg(sdkErrorText(permission)).arg(static_cast<int>(permission));
        setParticipantVideoStatus(detail);
        return false;
    }
    // Linux delivers remote camera frames through this API. Frames are used
    // only by the image provider; this app does not write a recording file.
    // Use the permission/start results, not HasRawdataLicense(), as the gate.
    const auto result = recording->StartRawRecording();
    if (!succeeded(result)) {
        setParticipantVideoStatus(QStringLiteral("Could not start participant video: %1 (code %2).")
            .arg(sdkErrorText(result)).arg(static_cast<int>(result)));
        return false;
    }
    m_rawVideoStarted = true;
    setParticipantVideoStatus({});
    qInfo() << "[Meeting SDK][Video] Raw video receiving session started for on-screen display.";
    return true;
}

void MeetingSDKAdapter::clearVideoRenderers()
{
    const QList<unsigned int> current = m_videoRenderers.keys();
    for (unsigned int userId : current) {
        removeVideoRenderer(userId);
    }
}

void MeetingSDKAdapter::removeVideoRenderer(unsigned int userId)
{
    const auto handle = m_videoRenderers.take(userId);
    if (handle.renderer) {
        handle.renderer->unSubscribe();
        ZOOMSDK::destroyRenderer(handle.renderer);
    }
    delete handle.delegate;
    emit videoFrameRemoved(userId);
}

void MeetingSDKAdapter::clearMeetingData()
{
    m_lastChatMessages.clear();
    emit chatMessagesChanged({});
    m_toolSharing = m_toolLocked = m_toolWaitingRoom = false;
    emit meetingToolsChanged(false, false, false);
    emit meetingToolError({});
    qInfo() << "[Meeting SDK][Meeting] Clearing participant/video state; active renderers=" << m_videoRenderers.size();
    m_participantRefreshTimer.stop();
    clearVideoRenderers();
    m_lastCpuBusy = m_lastCpuTotal = 0;
    m_videoQualityTier = m_videoQualityPressure = m_videoQualityRecovery = 0;
    m_cameraFrameRateApplied = false;
    if (m_rawVideoStarted && m_inMeeting && m_meetingService) {
        if (auto *recording = m_meetingService->GetMeetingRecordingController()) {
            recording->StopRawRecording();
        }
    }
    m_rawVideoStarted = false;
    m_rawVideoRetryTimer.invalidate();
    setParticipantVideoStatus({});
    if (!m_lastParticipants.isEmpty()) {
        m_lastParticipants.clear();
        emit participantsChanged(QVariantList{});
    }
}

void MeetingSDKAdapter::publishVideoFrame(unsigned int userId, quint64 generation, const QImage &frame)
{
    QMetaObject::invokeMethod(this, [this, userId, generation, frame]() {
        const auto handle = m_videoRenderers.constFind(userId);
        if (handle != m_videoRenderers.cend() && handle->generation == generation) {
            emit videoFrameReady(userId, frame);
        }
    }, Qt::QueuedConnection);
}

#endif


bool MeetingSDKAdapter::performMeetingTool(const QString &action)
{
    emit meetingToolError({});
#ifdef USE_NATIVE_MEETING_SDK
    if (!m_inMeeting || !m_meetingService) return false;
    auto result = ZOOMSDK::SDKERR_WRONG_USAGE;
    auto *people = m_meetingService->GetMeetingParticipantsController();
    auto *self = people ? people->GetMySelfUser() : nullptr;
    const bool host = self && (self->GetUserRole() == ZOOMSDK::USERROLE_HOST
                              || self->GetUserRole() == ZOOMSDK::USERROLE_COHOST);
    const bool shareAction = action == "startShare" || action == "stopShare";
    if (!shareAction && !host) {
        emit meetingToolError(QStringLiteral("Only the host or co-host can use this tool."));
        return false;
    }
    if (shareAction) {
        auto *share = m_meetingService->GetMeetingShareController();
        if (!share) {
            emit meetingToolError(QStringLiteral("The Zoom screen-sharing controller is unavailable."));
            return false;
        }
        if (action == "startShare") {
            share->SetEvent(this);
            ZOOMSDK::CannotShareReasonType reason {};
            if (!share->CanStartShare(reason)) {
                emit meetingToolError(QStringLiteral("Zoom is blocking screen sharing for this meeting (reason %1).")
                                          .arg(static_cast<int>(reason)));
                return false;
            }
            const QByteArray monitorId = primaryMonitorId();
            if (monitorId.isEmpty()) {
                emit meetingToolError(QStringLiteral("Screen sharing requires a primary display in an X11 desktop session."));
                return false;
            }
            result = share->StartMonitorShare(monitorId.constData());
        } else {
            result = share->StopShare();
        }
        if (!succeeded(result)) {
            const QString message = action == "startShare"
                ? QStringLiteral("Zoom could not start sharing the primary display: %1 (code %2).")
                : QStringLiteral("Zoom could not stop screen sharing: %1 (code %2).");
            emit meetingToolError(message.arg(sdkErrorText(result)).arg(static_cast<int>(result)));
            return false;
        }
    } else if (action == "lock") result = m_meetingService->LockMeeting();
    else if (action == "unlock") result = m_meetingService->UnlockMeeting();
    else if (action == "enableWaiting" || action == "disableWaiting") {
        if (auto *waiting = m_meetingService->GetMeetingWaitingRoomController())
            result = waiting->EnableWaitingRoomOnEntry(action == "enableWaiting");
    } else if (action == "muteAll") {
        if (auto *audio = m_meetingService->GetMeetingAudioController()) result = audio->MuteAudio(0, true);
    }
    if (!succeeded(result)) {
        emit meetingToolError(QStringLiteral("Zoom could not complete this action: %1").arg(sdkErrorText(result)));
        return false;
    }
    refreshMeetingTools();
    return true;
#else
    Q_UNUSED(action)
    emit meetingToolError(QStringLiteral("This meeting tool requires the native Zoom SDK."));
    return false;
#endif
}

bool MeetingSDKAdapter::sendChatMessage(const QString &text)
{
    emit meetingToolError({});
#ifdef USE_NATIVE_MEETING_SDK
    if (!m_inMeeting || !m_meetingService || text.trimmed().isEmpty() || text.size() > 4096) return false;
    auto *chat = m_meetingService->GetMeetingChatController();
    auto *builder = chat ? chat->GetChatMessageBuilder() : nullptr;
    if (!builder) {
        emit meetingToolError(QStringLiteral("Meeting chat is unavailable."));
        return false;
    }
    const auto content = text.toUtf8();
    auto *message = builder->Clear()->SetContent(content.constData())->SetReceiver(0)
                        ->SetMessageType(ZOOMSDK::SDKChatMessageType_To_All)->Build();
    const auto result = message ? chat->SendChatMsgTo(message) : ZOOMSDK::SDKERR_INVALID_PARAMETER;
    if (!succeeded(result)) {
        emit meetingToolError(QStringLiteral("Message was not sent: %1").arg(sdkErrorText(result)));
        return false;
    }
    // Message contents stay in the meeting session and are never written to logs.
    refreshMeetingTools();
    return true;
#else
    Q_UNUSED(text)
    emit meetingToolError(QStringLiteral("Meeting chat requires the native Zoom SDK."));
    return false;
#endif
}

#ifdef USE_NATIVE_MEETING_SDK
void MeetingSDKAdapter::onSharingStatus(ZOOMSDK::ZoomSDKSharingSourceInfo)
{
    QMetaObject::invokeMethod(this, &MeetingSDKAdapter::refreshMeetingTools, Qt::QueuedConnection);
}

void MeetingSDKAdapter::onFailedToStartShare()
{
    QMetaObject::invokeMethod(this, [this]() {
        if (m_inMeeting) emit meetingToolError(QStringLiteral("Zoom could not start capturing the primary display."));
    }, Qt::QueuedConnection);
}

void MeetingSDKAdapter::refreshMeetingTools()
{
    if (!m_inMeeting || !m_meetingService) return;
    auto *people = m_meetingService->GetMeetingParticipantsController();
    auto *self = people ? people->GetMySelfUser() : nullptr;
    auto *share = m_meetingService->GetMeetingShareController();
    auto *sources = share && self ? share->GetSharingSourceInfoList(self->GetUserID()) : nullptr;
    bool sharing = false;
    if (sources) {
        for (int i = 0; i < sources->GetCount(); ++i) {
            const auto status = sources->GetItem(i).status;
            sharing |= status == ZOOMSDK::Sharing_Self_Send_Begin
                       || status == ZOOMSDK::Sharing_Pause
                       || status == ZOOMSDK::Sharing_Resume;
        }
    }
    auto *waiting = m_meetingService->GetMeetingWaitingRoomController();
    const bool locked = m_meetingService->IsMeetingLocked();
    const bool waitingOn = waiting && waiting->IsWaitingRoomOnEntryFlagOn();
    if (sharing != m_toolSharing || locked != m_toolLocked || waitingOn != m_toolWaitingRoom) {
        m_toolSharing = sharing; m_toolLocked = locked; m_toolWaitingRoom = waitingOn;
        emit meetingToolsChanged(sharing, locked, waitingOn);
    }
    QVariantList messages;
    auto *chat = m_meetingService->GetMeetingChatController();
    auto *ids = chat ? chat->GetAllChatMessageID() : nullptr;
    if (ids) {
        for (int i = qMax(0, ids->GetCount() - 200); i < ids->GetCount(); ++i) {
            auto *message = chat->GetChatMessageById(ids->GetItem(i));
            if (!message) continue;
            messages.append(QVariantMap{{"id", fromZoomString(message->GetMessageID())},
                {"sender", fromZoomString(message->GetSenderDisplayName())},
                {"text", fromZoomString(message->GetContent())},
                {"privateMessage", !message->IsChatToAll()},
                {"time", QDateTime::fromSecsSinceEpoch(message->GetTimeStamp()).toString("h:mm")}});
        }
    }
    if (messages != m_lastChatMessages) {
        m_lastChatMessages = messages;
        emit chatMessagesChanged(messages);
    }
}
#endif

bool MeetingSDKAdapter::leaveMeeting()
{
#ifdef USE_NATIVE_MEETING_SDK
    return m_meetingService && m_inMeeting
        && succeeded(m_meetingService->Leave(ZOOMSDK::LEAVE_MEETING));
#else
    return false;
#endif
}

bool MeetingSDKAdapter::endMeetingForAll()
{
#ifdef USE_NATIVE_MEETING_SDK
    return m_meetingService && m_inMeeting
        && succeeded(m_meetingService->Leave(ZOOMSDK::END_MEETING));
#else
    return false;
#endif
}

bool MeetingSDKAdapter::setAudioMute(bool mute)
{
#ifndef USE_NATIVE_MEETING_SDK
    Q_UNUSED(mute)
    return false;
#else
    if (!m_meetingService || !m_inMeeting) {
        return false;
    }
    auto *audio = m_meetingService->GetMeetingAudioController();
    const unsigned int userId = selfUserId();
    if (!audio || userId == 0) {
        return false;
    }
    const ZOOMSDK::SDKError error = mute ? audio->MuteAudio(userId) : audio->UnMuteAudio(userId);
    if (!succeeded(error)) {
        qWarning() << "[Meeting SDK] Audio mute change failed:" << sdkErrorText(error);
        return false;
    }
    m_audioMuted = mute;
    emit audioStatusChanged(mute);
    return true;
#endif
}

bool MeetingSDKAdapter::setVideoMute(bool mute)
{
#ifndef USE_NATIVE_MEETING_SDK
    Q_UNUSED(mute)
    return false;
#else
    if (!m_meetingService || !m_inMeeting) {
        return false;
    }
    auto *video = m_meetingService->GetMeetingVideoController();
    if (!video) {
        return false;
    }
    const ZOOMSDK::SDKError error = mute ? video->MuteVideo() : video->UnmuteVideo();
    if (!succeeded(error)) {
        qWarning() << "[Meeting SDK] Video mute change failed:" << sdkErrorText(error);
        return false;
    }
    m_videoMuted = mute;
    emit videoStatusChanged(mute);
    return true;
#endif
}

#ifdef USE_NATIVE_MEETING_SDK

void MeetingSDKAdapter::onAuthenticationReturn(ZOOMSDK::AuthResult result)
{
    m_authenticated = result == ZOOMSDK::AUTHRET_SUCCESS;
    const qint64 elapsedMs = m_authTimer.isValid() ? m_authTimer.elapsed() : -1;
    m_authProgressTimer.stop();
    m_authTimer.invalidate();
    m_authSlowWarningLogged = false;
    if (!m_pendingJwt.isEmpty()) {
        m_pendingJwt.fill('\0');
        m_pendingJwt.clear();
    }
    if (!m_pendingPublicAppKey.isEmpty()) {
        m_pendingPublicAppKey.fill('\0');
        m_pendingPublicAppKey.clear();
    }
    qInfo().noquote() << "[Meeting SDK][Auth] Attempt" << m_authAttempt
                      << "callback after" << elapsedMs << "ms:"
                      << authResultText(result)
                      << "[code" << static_cast<int>(result) << "]";
    qInfo() << "[Meeting SDK][Auth] Temporary authentication buffer cleared after callback.";
    emit connectionStateChanged(m_authenticated ? 1 : 2);
    emit pairResult(m_authenticated,
                    m_authenticated ? QStringLiteral("Meeting SDK Endpoint") : QString(),
                    m_authenticated ? QStringLiteral("Meeting SDK authenticated")
                                    : QStringLiteral("Meeting SDK authentication failed: %1 [code %2]")
                                          .arg(authResultText(result))
                                          .arg(static_cast<int>(result)));

    if (m_joinAfterAuthentication) {
        m_joinAfterAuthentication = false;
        if (m_authenticated) {
            qInfo() << "[Meeting SDK][Join] Authentication succeeded; continuing the queued meeting join.";
            QTimer::singleShot(0, this, [this]() { continuePendingJoinWithOAuth(); });
        } else {
            qWarning() << "[Meeting SDK][Join] Queued meeting join cancelled because authentication failed.";
            m_pendingPasscode.clear();
            m_pendingMeetingId.clear();
            emit meetingStatusChanged(QStringLiteral("FAILED"), {}, {});
        }
    }
}

void MeetingSDKAdapter::onLoginReturnWithReason(ZOOMSDK::LOGINSTATUS, ZOOMSDK::IAccountInfo *, ZOOMSDK::LoginFailReason) {}
void MeetingSDKAdapter::onLogout() { m_authenticated = false; }
void MeetingSDKAdapter::onZoomIdentityExpired() { m_authenticated = false; emit connectionStateChanged(2); }
void MeetingSDKAdapter::onZoomAuthIdentityExpired() { qWarning() << "[Meeting SDK] Authentication expires within 10 minutes."; }

void MeetingSDKAdapter::onMeetingStatusChanged(ZOOMSDK::MeetingStatus status, int result)
{
    qInfo() << "[Meeting SDK][Meeting] Status callback: status=" << static_cast<int>(status)
            << "result=" << result;
    QString state = QStringLiteral("IDLE");
    if ((status == ZOOMSDK::MEETING_STATUS_INMEETING
         || status == ZOOMSDK::MEETING_STATUS_FAILED
         || status == ZOOMSDK::MEETING_STATUS_ENDED)
        && !m_pendingAppPrivilegeToken.isEmpty()) {
        m_pendingAppPrivilegeToken.fill('\0');
        m_pendingAppPrivilegeToken.clear();
        qInfo() << "[Zoom OAuth] Local-recording join token memory cleared.";
    }
    if (status == ZOOMSDK::MEETING_STATUS_CONNECTING || status == ZOOMSDK::MEETING_STATUS_RECONNECTING) {
        state = QStringLiteral("CONNECTING");
    } else if (status == ZOOMSDK::MEETING_STATUS_WAITINGFORHOST) {
        state = QStringLiteral("WAITING_FOR_HOST");
    } else if (status == ZOOMSDK::MEETING_STATUS_IN_WAITING_ROOM) {
        state = QStringLiteral("WAITING_ROOM");
    } else if (status == ZOOMSDK::MEETING_STATUS_INMEETING) {
        state = QStringLiteral("IN_MEETING");
        m_inMeeting = true;
        if (auto *recording = m_meetingService->GetMeetingRecordingController()) {
            const auto eventResult = recording->SetEvent(this);
            if (!succeeded(eventResult)) {
                qWarning() << "[Meeting SDK][Video] Could not register video permission callbacks:"
                           << sdkErrorText(eventResult);
            }
        }
        if (auto *info = m_meetingService->GetMeetingInfo()) {
            m_pendingMeetingId = QString::number(info->GetMeetingNumber());
            m_meetingTopic = fromZoomString(info->GetMeetingTopic());
        }
        if (auto *audio = m_meetingService->GetMeetingAudioController()) {
            const ZOOMSDK::SDKError audioResult = audio->JoinVoip();
            if (!succeeded(audioResult) && audioResult != ZOOMSDK::SDKERR_WRONG_USAGE) {
                qWarning() << "[Meeting SDK] JoinVoip failed:" << sdkErrorText(audioResult);
            }
        }
        refreshParticipants();
        m_participantRefreshTimer.start();
    } else if (status == ZOOMSDK::MEETING_STATUS_FAILED) {
        state = QStringLiteral("FAILED");
        m_inMeeting = false;
        qWarning() << "[Meeting SDK] Meeting failed with code" << result;
        clearMeetingData();
    } else if (status == ZOOMSDK::MEETING_STATUS_ENDED || status == ZOOMSDK::MEETING_STATUS_IDLE) {
        state = QStringLiteral("ENDED");
        m_inMeeting = false;
        clearMeetingData();
    } else if (status == ZOOMSDK::MEETING_STATUS_DISCONNECTING) {
        state = QStringLiteral("DISCONNECTING");
    }

    emit meetingStatusChanged(state, m_pendingMeetingId, m_meetingTopic);
    qInfo().noquote() << "[Meeting SDK][Meeting] Mapped state:" << state << "result=" << result;
    if (!m_inMeeting && (status == ZOOMSDK::MEETING_STATUS_ENDED || status == ZOOMSDK::MEETING_STATUS_FAILED)) {
        m_pendingPasscode.clear();
        m_pendingMeetingId.clear();
        m_meetingTopic.clear();
    }
}

void MeetingSDKAdapter::onMeetingStatisticsWarningNotification(ZOOMSDK::StatisticsWarningType) {}

void MeetingSDKAdapter::onRecordPrivilegeChanged(bool canRecord)
{
    QTimer::singleShot(0, this, [this, canRecord]() {
        if (!m_inMeeting) {
            return;
        }
        if (!canRecord) {
            clearVideoRenderers();
            m_rawVideoStarted = false;
            setParticipantVideoStatus(QStringLiteral("Participant video permission was removed. Ask the host to allow Bigbuddi to record to computer."));
        }
        m_rawVideoRetryTimer.invalidate();
        refreshParticipants();
    });
}

void MeetingSDKAdapter::onRecordingStatus(ZOOMSDK::RecordingStatus status)
{
    if (status != ZOOMSDK::Recording_Stop && status != ZOOMSDK::Recording_Fail) {
        return;
    }
    QTimer::singleShot(0, this, [this]() {
        if (!m_inMeeting) {
            return;
        }
        clearVideoRenderers();
        m_rawVideoStarted = false;
        m_rawVideoRetryTimer.start();
        setParticipantVideoStatus(QStringLiteral("Zoom stopped the participant video receiving session; waiting to restart."));
    });
}

void MeetingSDKAdapter::onMeetingParameterNotification(const ZOOMSDK::MeetingParameter *parameter)
{
    if (!parameter) {
        return;
    }
    if (parameter->meeting_number != 0) {
        m_pendingMeetingId = QString::number(parameter->meeting_number);
    }
    m_meetingTopic = fromZoomString(parameter->meeting_topic);
}

void MeetingSDKAdapter::onSuspendParticipantsActivities() {}
void MeetingSDKAdapter::onAICompanionActiveChangeNotice(bool) {}

void MeetingSDKAdapter::onMeetingTopicChanged(const zchar_t *topic)
{
    m_meetingTopic = fromZoomString(topic);
    if (m_inMeeting) {
        emit meetingStatusChanged(QStringLiteral("IN_MEETING"), m_pendingMeetingId, m_meetingTopic);
    }
}

void MeetingSDKAdapter::onMeetingFullToWatchLiveStream(const zchar_t *) {}
void MeetingSDKAdapter::onUserNetworkStatusChanged(ZOOMSDK::MeetingComponentType,
                                                    ZOOMSDK::ConnectionQuality,
                                                    unsigned int,
                                                    bool) {}

unsigned int MeetingSDKAdapter::selfUserId() const
{
    if (!m_meetingService) {
        return 0;
    }
    auto *participants = m_meetingService->GetMeetingParticipantsController();
    auto *self = participants ? participants->GetMySelfUser() : nullptr;
    return self ? self->GetUserID() : 0;
}

QString MeetingSDKAdapter::sdkErrorText(ZOOMSDK::SDKError error)
{
    QString name;
    switch (error) {
    case ZOOMSDK::SDKERR_SUCCESS: name = QStringLiteral("success"); break;
    case ZOOMSDK::SDKERR_NO_IMPL: name = QStringLiteral("not implemented"); break;
    case ZOOMSDK::SDKERR_WRONG_USAGE: name = QStringLiteral("wrong usage"); break;
    case ZOOMSDK::SDKERR_INVALID_PARAMETER: name = QStringLiteral("invalid parameter"); break;
    case ZOOMSDK::SDKERR_MODULE_LOAD_FAILED: name = QStringLiteral("module load failed"); break;
    case ZOOMSDK::SDKERR_MEMORY_FAILED: name = QStringLiteral("memory allocation failed"); break;
    case ZOOMSDK::SDKERR_SERVICE_FAILED: name = QStringLiteral("internal service failed"); break;
    case ZOOMSDK::SDKERR_UNINITIALIZE: name = QStringLiteral("SDK is not initialized"); break;
    case ZOOMSDK::SDKERR_UNAUTHENTICATION: name = QStringLiteral("SDK is not authenticated"); break;
    case ZOOMSDK::SDKERR_NO_PERMISSION: name = QStringLiteral("permission denied"); break;
    case ZOOMSDK::SDKERR_UNKNOWN: name = QStringLiteral("unknown error"); break;
    case ZOOMSDK::SDKERR_OTHER_SDK_INSTANCE_RUNNING: name = QStringLiteral("another SDK instance is running"); break;
    case ZOOMSDK::SDKERR_INTERNAL_ERROR: name = QStringLiteral("SDK internal error"); break;
    case ZOOMSDK::SDKERR_TOO_FREQUENT_CALL: name = QStringLiteral("API called too frequently"); break;
    case ZOOMSDK::SDKERR_DOMAIN_DONT_SUPPORT: name = QStringLiteral("domain is not supported"); break;
    default: name = QStringLiteral("SDK error"); break;
    }
    return QStringLiteral("%1 [code %2]").arg(name).arg(static_cast<int>(error));
}

#endif
