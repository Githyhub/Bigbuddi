/**
 * MeetingSDKAdapter.cpp
 *
 * Welcome to the heart of OpenRoom's Zoom integration!
 *
 * What is this file?
 * This adapter serves as the native C++ bridge between OpenRoom and Zoom's official
 * Linux Meeting SDK (specifically optimized for ARM64 Linux on devices like the NVIDIA Jetson).
 *
 * How it works behind the scenes:
 * 1. Authentication & Security:
 *    Instead of hardcoding API keys, we store the OAuth Client ID and Client Secret
 *    inside Ubuntu Keyring / GNOME Secret Service using QtKeychain. For every meeting,
 *    we generate a short-lived, cryptographically signed HS256 JWT on-device.
 * 2. Raw Video Pipeline:
 *    Zoom's native SDK passes video raw data as YUV420 (I420) buffers. We convert those
 *    buffers into efficient QImage (Format_RGB32) frames and stream them into QML via
 *    the custom QQuickImageProvider (`image://meetingvideo/<userId>`).
 * 3. Thread-Safety:
 *    Zoom SDK callbacks execute on external worker threads spawned by the SDK shared library.
 *    Whenever we update Qt state or notify QML, we ensure signals are dispatched cleanly
 *    across thread boundaries using Qt's event loop (`Qt::QueuedConnection`).
 *
 * If you are debugging:
 * - Check auth failure reasons in authResultText().
 * - Ensure system clock is synchronized (NTP) on the Jetson, as JWT validation rejects
 *   tokens with skewed `iat` or `exp` timestamps.
 */

#include "MeetingSDKAdapter.h"

#include <QDateTime>
#include <QDebug>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QMessageAuthenticationCode>
#include <QHostInfo>
#include <QMetaObject>
#include <QRegularExpression>
#include <QSet>
#include <QSettings>
#include <QTransform>
#include <QUrl>
#include <QVariantMap>

#ifdef USE_NATIVE_MEETING_SDK
#include <qt6keychain/keychain.h>
#endif

#ifdef USE_NATIVE_MEETING_SDK

namespace {

constexpr auto keychainService = "OpenRoom Meeting SDK";
constexpr auto keychainSecretKey = "client-secret";
constexpr auto settingsClientIdKey = "meetingSdk/clientId";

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
    MeetingVideoRendererDelegate(MeetingSDKAdapter *owner, unsigned int userId)
        : m_owner(owner)
        , m_userId(userId)
    {
    }

    void onRendererBeDestroyed() override {}

    void onRawDataFrameReceived(YUVRawDataI420 *data) override
    {
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (now - m_lastFrameMs < 100) {
            return;
        }
        m_lastFrameMs = now;

        QImage frame = convertI420Frame(data);
        if (m_owner && !frame.isNull()) {
            m_owner->publishVideoFrame(m_userId, frame);
        }
    }

    void onRawDataStatusChanged(RawDataStatus) override {}
    void onShareCursorDataReceived(ZoomSDKShareCursorData) override {}

private:
    MeetingSDKAdapter *m_owner = nullptr;
    unsigned int m_userId = 0;
    qint64 m_lastFrameMs = 0;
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
    init.strBrandingName = "OpenRoom";
    init.emLanguageID = ZOOMSDK::LANGUAGE_English;
    init.enableLogByDefault = true;
    init.uiLogFileSize = 5;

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
    error = m_authService->SetEvent(this);
    if (!succeeded(error)) {
        qCritical() << "[Meeting SDK] Registering the authentication callback failed:"
                    << sdkErrorText(error);
        ZOOMSDK::DestroyAuthService(m_authService);
        m_authService = nullptr;
        ZOOMSDK::CleanUPSDK();
        emit sdkInitialized(false);
        return false;
    }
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
    m_initialized = true;
    qInfo() << "[Meeting SDK][Init] Meeting service created; SDK is ready for authentication.";
    loadStoredCredentials();
    qInfo() << "[Meeting SDK][Init] Authentication will start from RoomEngine or when a meeting is joined.";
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
    if (m_authPending) {
        qWarning().noquote() << "[Meeting SDK][Auth] Authentication request ignored because attempt"
                             << m_authAttempt << "is still pending; the active JWT buffer was preserved.";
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
    m_authenticated = false;
    m_authSlowWarningLogged = false;
    m_authPending = true;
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
        m_authPending = false;
        return false;
    }
    qInfo().noquote() << "[Meeting SDK][Auth] Attempt" << attempt
                      << "SDKAuth accepted the request; authentication is asynchronous.";
    return true;
#endif
}

void MeetingSDKAdapter::setDirectJwt(const QString &jwt)
{
    m_directJwt = jwt.trimmed();
}

bool MeetingSDKAdapter::isJwtValidAndNotExpired(const QString &jwt)
{
    const QString trimmed = jwt.trimmed();
    const QStringList parts = trimmed.split(QLatin1Char('.'));
    if (parts.size() != 3) {
        return false;
    }

    QByteArray b64 = parts.at(1).toLatin1();
    b64.replace('-', '+').replace('_', '/');
    while (b64.size() % 4 != 0) {
        b64.append('=');
    }

    const QJsonObject payload = QJsonDocument::fromJson(QByteArray::fromBase64(b64)).object();
    if (payload.isEmpty()) {
        return false;
    }

    const QString appKey = payload.value(QStringLiteral("appKey")).toString();
    const qint64 exp = payload.value(QStringLiteral("exp")).toVariant().toLongLong();
    const qint64 tokenExp = payload.value(QStringLiteral("tokenExp")).toVariant().toLongLong();
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    if (appKey.isEmpty() || exp <= now || tokenExp <= now) {
        return false;
    }
    return true;
}

bool MeetingSDKAdapter::saveCredentials(const QString &clientId, const QString &clientSecret)
{
#ifndef USE_NATIVE_MEETING_SDK
    Q_UNUSED(clientId)
    Q_UNUSED(clientSecret)
    return false;
#else
    const QString normalizedClientId = clientId.trimmed();
    const QString normalizedClientSecret = clientSecret.trimmed();
    if (normalizedClientId.isEmpty() || normalizedClientId.size() > 512
        || normalizedClientSecret.isEmpty() || normalizedClientSecret.size() > 2048) {
        qWarning() << "[Meeting SDK][Credentials] Save rejected: Client ID or Client Secret is empty or too long.";
        emit credentialsStateChanged(hasStoredCredentials(), QStringLiteral("Enter a valid Client ID and Client Secret"));
        return false;
    }

    auto *job = new QKeychain::WritePasswordJob(QString::fromLatin1(keychainService), this);
    job->setAutoDelete(false);
    job->setKey(QString::fromLatin1(keychainSecretKey));
    job->setTextData(normalizedClientSecret);
    QByteArray secretBytes = normalizedClientSecret.toUtf8();
    connect(job, &QKeychain::Job::finished, this,
            [this, job, normalizedClientId, secretBytes](QKeychain::Job *) mutable {
        if (job->error() != QKeychain::NoError) {
            qWarning().noquote() << "[Meeting SDK][Credentials] Keyring save failed:"
                                 << job->errorString();
            emit credentialsStateChanged(hasStoredCredentials(),
                QStringLiteral("Could not save to Ubuntu Keyring: %1").arg(job->errorString()));
        } else {
            QSettings settings;
            settings.setValue(QString::fromLatin1(settingsClientIdKey), normalizedClientId);
            settings.sync();
            if (!m_clientSecret.isEmpty()) {
                m_clientSecret.fill('\0');
            }
            m_clientId = normalizedClientId;
            m_clientSecret = secretBytes;
            qInfo() << "[Meeting SDK][Credentials] Client ID and Client Secret stored in Ubuntu Keyring; values are redacted.";
            emit credentialsStateChanged(true, QStringLiteral("Meeting SDK credentials saved securely"));
            // Re-authenticating an already authenticated SDK while a join is in
            // progress can disturb the meeting-service state. The credentials
            // are persisted now and will be used for the next SDK session.
            if (!m_authenticated && !m_authPending) {
                authenticateWithStoredCredentials();
            } else {
                qInfo() << "[Meeting SDK][Credentials] Existing SDK authentication preserved; skipped redundant SDKAuth.";
            }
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
            QSettings settings;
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

#ifdef USE_NATIVE_MEETING_SDK

void MeetingSDKAdapter::loadStoredCredentials()
{
    if (m_credentialsLoading) {
        return;
    }
    m_credentialsLoading = true;
    const QString storedClientId = QSettings().value(QString::fromLatin1(settingsClientIdKey)).toString().trimmed();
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
            m_clientSecret = job->textData().trimmed().toUtf8();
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

bool MeetingSDKAdapter::authenticateWithStoredCredentials(const QString &meetingId)
{
    if (!hasStoredCredentials()) {
        qWarning() << "[Meeting SDK][Auth] Cannot authenticate: no Client ID or Secret stored.";
        return false;
    }
    const QString token = generateMeetingJwt(meetingId);
    if (token.isEmpty()) {
        qWarning() << "[Meeting SDK][Auth] Could not generate JWT from stored credentials.";
        return false;
    }
    qInfo() << "[Meeting SDK][Auth] Authenticating SDK using stored Client ID & Client Secret (password)...";
    return authenticate(token);
}

QString MeetingSDKAdapter::generateMeetingJwt(const QString &meetingId) const
{
    if (!hasStoredCredentials()) {
        return {};
    }

    const qint64 now = QDateTime::currentSecsSinceEpoch();
    // Never manufacture a future timestamp. A fixed lower bound eventually becomes
    // wrong and causes Zoom to reject an otherwise valid JWT as not-yet-valid.
    constexpr qint64 minimumSaneEpoch = 1577836800; // 2020-01-01T00:00:00Z
    if (now < minimumSaneEpoch) {
        qWarning() << "[Meeting SDK][Auth] System clock is not initialized; refusing to generate a JWT. Enable NTP and retry.";
        return {};
    }

    const qint64 issuedAt = now - 30;
    const qint64 expiresAt = issuedAt + 3600;
    const QJsonObject header {
        { QStringLiteral("alg"), QStringLiteral("HS256") },
        { QStringLiteral("typ"), QStringLiteral("JWT") }
    };
    QJsonObject payload {
        { QStringLiteral("appKey"), m_clientId },
        { QStringLiteral("iat"), issuedAt },
        { QStringLiteral("exp"), expiresAt },
        { QStringLiteral("tokenExp"), expiresAt }
    };

    if (!meetingId.isEmpty()) {
        payload.insert(QStringLiteral("mn"), meetingId);
        payload.insert(QStringLiteral("role"), 0);
    }

    const QByteArray encodedHeader = base64Url(QJsonDocument(header).toJson(QJsonDocument::Compact));
    const QByteArray encodedPayload = base64Url(QJsonDocument(payload).toJson(QJsonDocument::Compact));
    const QByteArray signingInput = encodedHeader + '.' + encodedPayload;
    QByteArray signature = QMessageAuthenticationCode::hash(
        signingInput, m_clientSecret, QCryptographicHash::Sha256);
    const QByteArray token = signingInput + '.' + base64Url(signature);
    signature.fill('\0');
    qInfo().noquote() << "[Meeting SDK][Auth] Generated a one-hour"
                      << (meetingId.isEmpty() ? "native SDK" : "meeting-bound")
                      << "JWT in memory; token and claims are redacted.";
    return QString::fromLatin1(token);
}

#endif

void MeetingSDKAdapter::shutdown()
{
#ifdef USE_NATIVE_MEETING_SDK
    if (!m_initialized) {
        return;
    }
    clearMeetingData();
    if (m_meetingService) {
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
#endif
    m_initialized = false;
    m_authenticated = false;
    m_inMeeting = false;
    m_authProgressTimer.stop();
    m_authTimer.invalidate();
    m_authSlowWarningLogged = false;
    m_authPending = false;
    if (!m_pendingJwt.isEmpty()) {
        m_pendingJwt.fill('\0');
        m_pendingJwt.clear();
    }
    if (!m_clientSecret.isEmpty()) {
        m_clientSecret.fill('\0');
        m_clientSecret.clear();
    }
    m_clientId.clear();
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
#ifndef USE_NATIVE_MEETING_SDK
    Q_UNUSED(meetingId)
    Q_UNUSED(passcode)
    return false;
#else
    if (!m_initialized || !m_meetingService) {
        qWarning() << "[Meeting SDK] Join rejected: SDK is unavailable.";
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

    const ZOOMSDK::MeetingStatus sdkStatus = m_meetingService->GetMeetingStatus();
    const bool canSubmitJoin = sdkStatus == ZOOMSDK::MEETING_STATUS_IDLE
        || sdkStatus == ZOOMSDK::MEETING_STATUS_FAILED
        || sdkStatus == ZOOMSDK::MEETING_STATUS_ENDED;
    if (!canSubmitJoin) {
        const bool sameRequest = normalized == m_pendingMeetingId;
        const QString statusName = meetingStatusText(sdkStatus);
        if (sameRequest) {
            qInfo().noquote() << "[Meeting SDK][Join] Duplicate join suppressed; the original request is still"
                              << statusName << "(status" << static_cast<int>(sdkStatus) << ").";
            const QString uiState = sdkStatus == ZOOMSDK::MEETING_STATUS_WAITINGFORHOST
                ? QStringLiteral("WAITING_FOR_HOST")
                : (sdkStatus == ZOOMSDK::MEETING_STATUS_IN_WAITING_ROOM
                    ? QStringLiteral("WAITING_ROOM")
                    : (sdkStatus == ZOOMSDK::MEETING_STATUS_INMEETING
                        ? QStringLiteral("IN_MEETING")
                        : QStringLiteral("CONNECTING")));
            emit meetingStatusChanged(uiState, m_pendingMeetingId, m_meetingTopic);
            return true;
        }

        qWarning().noquote() << "[Meeting SDK][Join] A different meeting cannot be joined while the SDK is"
                             << statusName << "(status" << static_cast<int>(sdkStatus)
                             << "). Leave or cancel the current attempt first.";
        return false;
    }

    m_pendingMeetingId = normalized;
    m_pendingPasscode = passcode;

    if (!m_authenticated) {
        m_joinAfterAuthentication = true;
        if (m_authPending) {
            qInfo() << "[Meeting SDK][Join] Authentication is already pending; updated the queued meeting join.";
            emit meetingStatusChanged(QStringLiteral("AUTHENTICATING"), m_pendingMeetingId, {});
            return true;
        }

        QString tokenToUse;
        const bool validCreds = hasStoredCredentials();
        const bool validDirectJwt = !m_directJwt.isEmpty() && isJwtValidAndNotExpired(m_directJwt);

        // Always prioritize stored Client ID & Secret credentials
        if (validCreds) {
            qInfo() << "[Meeting SDK][Join] Authenticating using stored Client ID & Client Secret credentials.";
            tokenToUse = generateMeetingJwt(normalized);
        } else if (validDirectJwt) {
            qInfo() << "[Meeting SDK][Join] No stored credentials found; falling back to direct JWT.";
            tokenToUse = m_directJwt;
        } else if (!m_directJwt.isEmpty()) {
            qWarning() << "[Meeting SDK][Join] The direct JWT is expired or missing required appKey/exp/tokenExp claims.";
        }

        if (tokenToUse.isEmpty()) {
            m_joinAfterAuthentication = false;
            qWarning() << "[Meeting SDK][Join] No valid authentication credentials available. Please save Client ID and Client Secret in Settings.";
            emit credentialsStateChanged(false, QStringLiteral("Please save Client ID and Client Secret in Settings before joining"));
            return false;
        }

        const bool accepted = authenticate(tokenToUse);
        if (!accepted) {
            m_joinAfterAuthentication = false;
            m_pendingPasscode.clear();
            qWarning() << "[Meeting SDK][Join] Authentication request could not be submitted.";
            return false;
        }
        qInfo() << "[Meeting SDK][Join] Meeting join queued until SDK authentication succeeds.";
        emit meetingStatusChanged(QStringLiteral("AUTHENTICATING"), m_pendingMeetingId, {});
        return true;
    }

    return submitPendingJoin();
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

    const ZOOMSDK::MeetingStatus sdkStatus = m_meetingService->GetMeetingStatus();
    if (sdkStatus != ZOOMSDK::MEETING_STATUS_IDLE
        && sdkStatus != ZOOMSDK::MEETING_STATUS_FAILED
        && sdkStatus != ZOOMSDK::MEETING_STATUS_ENDED) {
        qWarning().noquote() << "[Meeting SDK][Join] Pending join was not resubmitted because the SDK is already"
                             << meetingStatusText(sdkStatus) << "(status"
                             << static_cast<int>(sdkStatus) << ").";
        return false;
    }

    const QByteArray displayName = qEnvironmentVariable("OPENROOM_DISPLAY_NAME", "OpenRoom").toUtf8();
    const QByteArray passcodeUtf8 = m_pendingPasscode.toUtf8();

    ZOOMSDK::JoinParam join;
    join.userType = ZOOMSDK::SDK_UT_WITHOUT_LOGIN;
    auto &anonymous = join.param.withoutloginuserJoin;
    anonymous.meetingNumber = meetingNumber;
    anonymous.userName = displayName.constData();
    anonymous.psw = passcodeUtf8.constData();
    anonymous.isVideoOff = m_videoMuted;
    anonymous.isAudioOff = m_audioMuted;

    const ZOOMSDK::SDKError error = m_meetingService->Join(join);
    if (!succeeded(error)) {
        const ZOOMSDK::MeetingStatus failureStatus = m_meetingService->GetMeetingStatus();
        qWarning().noquote() << "[Meeting SDK][Join] Join failed:" << sdkErrorText(error)
                             << "current meeting status=" << meetingStatusText(failureStatus)
                             << "[" << static_cast<int>(failureStatus) << "]";
        m_pendingPasscode.clear();
        return false;
    }
    qInfo() << "[Meeting SDK][Join] Authenticated join request accepted; meeting number and passcode are redacted.";
    emit meetingStatusChanged(QStringLiteral("CONNECTING"), m_pendingMeetingId, {});
    return true;
}

void MeetingSDKAdapter::refreshParticipants()
{
    if (!m_inMeeting || !m_meetingService) {
        return;
    }

    auto *controller = m_meetingService->GetMeetingParticipantsController();
    auto *participantIds = controller ? controller->GetParticipantsList() : nullptr;
    if (!controller || !participantIds) {
        return;
    }

    QVariantList participants;
    QList<unsigned int> videoUserIds;
    constexpr int maximumVideoFeeds = 9;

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
    if (participants != m_lastParticipants) {
        m_lastParticipants = participants;
        emit participantsChanged(m_lastParticipants);
    }
}

void MeetingSDKAdapter::syncVideoRenderers(const QList<unsigned int> &videoUserIds)
{
    QSet<unsigned int> desired;
    for (unsigned int userId : videoUserIds) {
        desired.insert(userId);
    }

    const QList<unsigned int> current = m_videoRenderers.keys();
    for (unsigned int userId : current) {
        if (desired.contains(userId)) {
            continue;
        }
        VideoRendererHandle handle = m_videoRenderers.take(userId);
        if (handle.renderer) {
            handle.renderer->unSubscribe();
            ZOOMSDK::destroyRenderer(handle.renderer);
        }
        delete handle.delegate;
    }

    if (desired.isEmpty()) {
        return;
    }
    if (!ZOOMSDK::HasRawdataLicense()) {
        if (!m_rawDataUnavailableLogged) {
            m_rawDataUnavailableLogged = true;
            qWarning() << "[Meeting SDK][Video] Raw video is unavailable for this SDK app/account. Participant names will still be displayed.";
        }
        return;
    }

    for (unsigned int userId : videoUserIds) {
        if (m_videoRenderers.contains(userId)) {
            continue;
        }

        auto *delegate = new MeetingVideoRendererDelegate(this, userId);
        ZOOMSDK::IZoomSDKRenderer *renderer = nullptr;
        ZOOMSDK::SDKError error = ZOOMSDK::createRenderer(&renderer, delegate);
        if (!succeeded(error) || !renderer) {
            qWarning() << "[Meeting SDK][Video] Could not create a participant video renderer:"
                       << sdkErrorText(error);
            delete delegate;
            continue;
        }

        error = renderer->setRawDataResolution(ZOOMSDK::ZoomSDKResolution_360P);
        if (!succeeded(error)) {
            qWarning() << "[Meeting SDK][Video] Could not request 360p; using the SDK default resolution:"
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

        m_videoRenderers.insert(userId, VideoRendererHandle{renderer, delegate});
        qInfo() << "[Meeting SDK][Video] Participant video subscription active; user identity is redacted.";
    }
}

void MeetingSDKAdapter::clearMeetingData()
{
    m_participantRefreshTimer.stop();
    const QList<unsigned int> current = m_videoRenderers.keys();
    for (unsigned int userId : current) {
        VideoRendererHandle handle = m_videoRenderers.take(userId);
        if (handle.renderer) {
            handle.renderer->unSubscribe();
            ZOOMSDK::destroyRenderer(handle.renderer);
        }
        delete handle.delegate;
    }
    m_rawDataUnavailableLogged = false;
    if (!m_lastParticipants.isEmpty()) {
        m_lastParticipants.clear();
        emit participantsChanged(QVariantList{});
    }
}

void MeetingSDKAdapter::publishVideoFrame(unsigned int userId, const QImage &frame)
{
    emit videoFrameReady(userId, frame);
}

#endif

bool MeetingSDKAdapter::leaveMeeting()
{
#ifdef USE_NATIVE_MEETING_SDK
    if (!m_meetingService) {
        return false;
    }
    const ZOOMSDK::MeetingStatus status = m_meetingService->GetMeetingStatus();
    if (status == ZOOMSDK::MEETING_STATUS_IDLE
        || status == ZOOMSDK::MEETING_STATUS_FAILED
        || status == ZOOMSDK::MEETING_STATUS_ENDED
        || status == ZOOMSDK::MEETING_STATUS_UNKNOWN) {
        qInfo().noquote() << "[Meeting SDK][Leave] Nothing to leave; SDK status is"
                          << meetingStatusText(status) << "[" << static_cast<int>(status) << "].";
        return false;
    }
    const ZOOMSDK::SDKError error = m_meetingService->Leave(ZOOMSDK::LEAVE_MEETING);
    if (!succeeded(error)) {
        qWarning().noquote() << "[Meeting SDK][Leave] Leave/cancel failed:"
                             << sdkErrorText(error) << "while SDK status was"
                             << meetingStatusText(status) << "[" << static_cast<int>(status) << "].";
        return false;
    }
    qInfo().noquote() << "[Meeting SDK][Leave] Leave/cancel accepted while SDK status was"
                      << meetingStatusText(status) << "[" << static_cast<int>(status) << "].";
    return true;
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
    // Zoom invokes this callback from an SDK-managed thread. Keep SDK-local
    // diagnostics here, then move all QObject/timer/UI state onto the Qt thread.
    if (result != ZOOMSDK::AUTHRET_SUCCESS) {
        const auto *lastError = ZOOMSDK::GetZoomLastError();
        if (lastError) {
            qWarning().noquote() << "[Meeting SDK][Auth] Zoom Last Error: type="
                                 << static_cast<int>(lastError->GetErrorType())
                                 << "code=" << static_cast<quint64>(lastError->GetErrorCode())
                                 << "desc=" << fromZoomString(lastError->GetErrorDescription());
        }
    }
    QMetaObject::invokeMethod(this, [this, result]() {
        handleAuthenticationReturn(result);
    }, Qt::QueuedConnection);
}

void MeetingSDKAdapter::handleAuthenticationReturn(ZOOMSDK::AuthResult result)
{
    m_authenticated = result == ZOOMSDK::AUTHRET_SUCCESS;
    m_authPending = false;
    const qint64 elapsedMs = m_authTimer.isValid() ? m_authTimer.elapsed() : -1;
    m_authProgressTimer.stop();
    m_authTimer.invalidate();
    m_authSlowWarningLogged = false;
    if (!m_pendingJwt.isEmpty()) {
        m_pendingJwt.fill('\0');
        m_pendingJwt.clear();
    }
    qInfo().noquote() << "[Meeting SDK][Auth] Attempt" << m_authAttempt
                      << "callback after" << elapsedMs << "ms:"
                      << authResultText(result)
                      << "[code" << static_cast<int>(result) << "]";
    qInfo() << "[Meeting SDK][Auth] JWT memory buffer cleared after callback.";
    emit connectionStateChanged(m_authenticated ? 1 : 2);
    const QString failReason = QStringLiteral("%1 [code %2]")
        .arg(authResultText(result)).arg(static_cast<int>(result));
    emit pairResult(m_authenticated,
                    m_authenticated ? QStringLiteral("Meeting SDK Endpoint") : QString(),
                    m_authenticated ? QStringLiteral("Meeting SDK authenticated")
                                    : QStringLiteral("Meeting SDK authentication failed: %1").arg(failReason));

    if (result == ZOOMSDK::AUTHRET_UNKNOWN || result == ZOOMSDK::AUTHRET_NETWORKISSUE) {
        const QString domain = qEnvironmentVariable("OPENROOM_ZOOM_WEB_DOMAIN", "https://zoom.us");
        const QString host = QUrl(domain).host().isEmpty() ? QStringLiteral("zoom.us") : QUrl(domain).host();
        QHostInfo::lookupHost(host, this, [this, host](const QHostInfo &info) {
            if (info.error() != QHostInfo::NoError || info.addresses().isEmpty()) {
                const QString message = QStringLiteral(
                    "Zoom authentication failed because DNS cannot resolve %1: %2")
                    .arg(host, info.errorString());
                qWarning().noquote() << "[Meeting SDK][Auth][Network]" << message;
                emit pairResult(false, {}, message);
            } else {
                qInfo().noquote() << "[Meeting SDK][Auth][Network] DNS resolved"
                                  << host << "to" << info.addresses().first().toString()
                                  << "; verify the Meeting SDK app credentials and outbound HTTPS access.";
            }
        });
    }

    if (m_joinAfterAuthentication) {
        m_joinAfterAuthentication = false;
        if (m_authenticated) {
            qInfo() << "[Meeting SDK][Join] Authentication succeeded; continuing the queued meeting join.";
            QTimer::singleShot(0, this, [this]() { submitPendingJoin(); });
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
    // Meeting callbacks are delivered by an SDK-managed thread. Return from
    // that callback before touching QObject state, timers, renderers, or QML.
    QMetaObject::invokeMethod(this, [this, status, result]() {
        handleMeetingStatusChanged(status, result);
    }, Qt::QueuedConnection);
}

void MeetingSDKAdapter::handleMeetingStatusChanged(ZOOMSDK::MeetingStatus status, int result)
{
    qInfo().noquote() << "[Meeting SDK][Status]" << meetingStatusText(status)
                      << "[" << static_cast<int>(status) << "] result=" << result;
    QString state = QStringLiteral("IDLE");
    if (status == ZOOMSDK::MEETING_STATUS_CONNECTING || status == ZOOMSDK::MEETING_STATUS_RECONNECTING) {
        state = QStringLiteral("CONNECTING");
    } else if (status == ZOOMSDK::MEETING_STATUS_WAITINGFORHOST) {
        state = QStringLiteral("WAITING_FOR_HOST");
    } else if (status == ZOOMSDK::MEETING_STATUS_IN_WAITING_ROOM) {
        state = QStringLiteral("WAITING_ROOM");
    } else if (status == ZOOMSDK::MEETING_STATUS_INMEETING) {
        state = QStringLiteral("IN_MEETING");
        m_inMeeting = true;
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
        state = status == ZOOMSDK::MEETING_STATUS_IDLE
            ? QStringLiteral("IDLE") : QStringLiteral("ENDED");
        m_inMeeting = false;
        clearMeetingData();
    } else if (status == ZOOMSDK::MEETING_STATUS_DISCONNECTING) {
        state = QStringLiteral("DISCONNECTING");
    }

    emit meetingStatusChanged(state, m_pendingMeetingId, m_meetingTopic);
    if (!m_inMeeting && (status == ZOOMSDK::MEETING_STATUS_ENDED || status == ZOOMSDK::MEETING_STATUS_FAILED)) {
        m_pendingPasscode.clear();
        m_pendingMeetingId.clear();
        m_meetingTopic.clear();
    }
}

void MeetingSDKAdapter::onMeetingStatisticsWarningNotification(ZOOMSDK::StatisticsWarningType) {}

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

QString MeetingSDKAdapter::meetingStatusText(ZOOMSDK::MeetingStatus status)
{
    switch (status) {
    case ZOOMSDK::MEETING_STATUS_IDLE: return QStringLiteral("idle");
    case ZOOMSDK::MEETING_STATUS_CONNECTING: return QStringLiteral("connecting");
    case ZOOMSDK::MEETING_STATUS_WAITINGFORHOST: return QStringLiteral("waiting for host");
    case ZOOMSDK::MEETING_STATUS_INMEETING: return QStringLiteral("in meeting");
    case ZOOMSDK::MEETING_STATUS_DISCONNECTING: return QStringLiteral("disconnecting");
    case ZOOMSDK::MEETING_STATUS_RECONNECTING: return QStringLiteral("reconnecting");
    case ZOOMSDK::MEETING_STATUS_FAILED: return QStringLiteral("failed");
    case ZOOMSDK::MEETING_STATUS_ENDED: return QStringLiteral("ended");
    case ZOOMSDK::MEETING_STATUS_UNKNOWN: return QStringLiteral("unknown");
    case ZOOMSDK::MEETING_STATUS_LOCKED: return QStringLiteral("locked");
    case ZOOMSDK::MEETING_STATUS_UNLOCKED: return QStringLiteral("unlocked");
    case ZOOMSDK::MEETING_STATUS_IN_WAITING_ROOM: return QStringLiteral("in waiting room");
    case ZOOMSDK::MEETING_STATUS_WEBINAR_PROMOTE: return QStringLiteral("webinar promote");
    case ZOOMSDK::MEETING_STATUS_WEBINAR_DEPROMOTE: return QStringLiteral("webinar depromote");
    case ZOOMSDK::MEETING_STATUS_JOIN_BREAKOUT_ROOM: return QStringLiteral("join breakout room");
    case ZOOMSDK::MEETING_STATUS_LEAVE_BREAKOUT_ROOM: return QStringLiteral("leave breakout room");
    case ZOOMSDK::MEETING_STATUS_JOIN_BACKSTAGE: return QStringLiteral("join backstage");
    case ZOOMSDK::MEETING_STATUS_LEAVE_BACKSTAGE: return QStringLiteral("leave backstage");
    }
    return QStringLiteral("unrecognized");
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
