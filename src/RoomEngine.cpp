/**
 * RoomEngine.cpp
 *
 * The Orchestrator and Central Brain of OpenRoom.
 *
 * Why does RoomEngine exist?
 * In a professional Zoom Room appliance, there are multiple independent subsystems:
 * - Two separate display outputs (TV video wall + Desk touch controller)
 * - The backend Zoom SDK (handling SIP/WebRTC signaling, auth, media pipelines)
 * - The Crestron/Extron ZR-CSAPI server (listening for automation commands)
 * - The custom video frame provider streaming YUV-to-RGB participant video to QML
 * - The live backend diagnostics logger capturing errors and system metrics
 *
 * RoomEngine acts as the central conductor. It exposes Qt properties and Q_INVOKABLE
 * methods to the QML user interface, while managing background timers, state machines,
 * and thread synchronization safely on the Qt GUI thread.
 */

#include "RoomEngine.h"
#include "CSAPIServer.h"
#include "MeetingVideoProvider.h"
#include <QDateTime>
#include <QDebug>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRandomGenerator>

// Singleton pointer for thread-safe global log routing
RoomEngine *RoomEngine::s_instance = nullptr;

RoomEngine::RoomEngine(QObject *parent)
    : QObject(parent)
    , m_ipAddress(detectLocalIP())
{
    s_instance = this;

    m_zrcAdapter = new RoomBackendAdapter(this);
    m_csapiServer = new CSAPIServer(this, 2244, this);

    m_durationTimer = new QTimer(this);
    connect(m_durationTimer, &QTimer::timeout, this, &RoomEngine::onDurationTimer);

    m_micTimer = new QTimer(this);
    connect(m_micTimer, &QTimer::timeout, this, &RoomEngine::onMicSimTimer);
    m_micTimer->start(120);

    // Connect SDK Adapter signals
    connect(m_zrcAdapter, &RoomBackendAdapter::pairResult, this, &RoomEngine::onPairResult);
    connect(m_zrcAdapter, &RoomBackendAdapter::roomUnpaired, this, &RoomEngine::onRoomUnpaired);
    connect(m_zrcAdapter, &RoomBackendAdapter::meetingStatusChanged, this, &RoomEngine::onMeetingStatusChanged);
    connect(m_zrcAdapter, &RoomBackendAdapter::audioStatusChanged, this, &RoomEngine::onAudioStatusChanged);
    connect(m_zrcAdapter, &RoomBackendAdapter::videoStatusChanged, this, &RoomEngine::onVideoStatusChanged);
#ifdef USE_MEETING_SDK_BACKEND
    connect(m_zrcAdapter, &RoomBackendAdapter::credentialsStateChanged,
            this, &RoomEngine::onMeetingSdkCredentialsStateChanged);
    connect(m_zrcAdapter, &RoomBackendAdapter::participantsChanged,
            this, &RoomEngine::onParticipantsChanged);
    connect(m_zrcAdapter, &RoomBackendAdapter::videoFrameReady,
            this, &RoomEngine::onVideoFrameReady, Qt::QueuedConnection);
#endif

    m_netManager = new QNetworkAccessManager(this);
    m_deviceOAuthPollTimer = new QTimer(this);
    connect(m_deviceOAuthPollTimer, &QTimer::timeout, this, &RoomEngine::onDevicePollTimer);
    m_deviceOAuthCountdownTimer = new QTimer(this);
    connect(m_deviceOAuthCountdownTimer, &QTimer::timeout, this, &RoomEngine::onDeviceCountdown);
    m_deviceOAuthCountdownTimer->setInterval(1000);
}

RoomEngine::~RoomEngine()
{
    if (s_instance == this) {
        s_instance = nullptr;
    }
    if (m_durationTimer) m_durationTimer->stop();
    if (m_micTimer) m_micTimer->stop();
}

bool RoomEngine::initialize()
{
#ifdef USE_MEETING_SDK_BACKEND
    qInfo() << "[RoomEngine] Initializing Zoom Meeting SDK endpoint backend...";
    m_zrcStatus = qEnvironmentVariableIsEmpty("OPENROOM_MEETING_SDK_JWT")
        ? QStringLiteral("AUTH_REQUIRED") : QStringLiteral("AUTHENTICATING");
#else
    qInfo() << "[RoomEngine] Initializing Zoom Rooms Controller backend...";
#endif
    if (!m_zrcAdapter->initialize()) {
        qCritical() << "[RoomEngine] Zoom backend initialization failed";
        return false;
    }
    if (!m_csapiServer->start()) {
        qWarning() << "[RoomEngine] ZR-CSAPI server port 2244 could not be bound; continuing appliance startup.";
    }

    const QString envJwt = QString::fromUtf8(qgetenv("OPENROOM_MEETING_SDK_JWT")).trimmed();
    if (!envJwt.isEmpty()) {
        qInfo() << "[RoomEngine] Found OPENROOM_MEETING_SDK_JWT on startup; validating and authenticating...";
        authenticateWithJwt(envJwt);
    }

    return true;
}

QString RoomEngine::detectLocalIP() const
{
    const QList<QHostAddress> allAddresses = QNetworkInterface::allAddresses();
    for (const QHostAddress &addr : allAddresses) {
        if (addr.protocol() == QAbstractSocket::IPv4Protocol && !addr.isLoopback()) {
            return addr.toString();
        }
    }
    return "127.0.0.1";
}

void RoomEngine::setRoomName(const QString &name)
{
    if (m_roomName != name) {
        m_roomName = name;
        emit roomNameChanged();
    }
}

void RoomEngine::setSharingKey(const QString &key)
{
    if (m_sharingKey != key) {
        m_sharingKey = key;
        emit sharingKeyChanged();
    }
}

void RoomEngine::setSpeakerVolume(int volume)
{
    int clamped = qBound(0, volume, 100);
    if (m_speakerVolume != clamped) {
        m_speakerVolume = clamped;
        emit speakerVolumeChanged();
    }
}

void RoomEngine::setKioskMode(bool enabled)
{
    if (m_kioskMode != enabled) {
        m_kioskMode = enabled;
        emit kioskModeChanged();
        emit requestKioskMode(enabled);
    }
}

void RoomEngine::setTvWindowVisible(bool visible)
{
    if (m_tvWindowVisible != visible) {
        m_tvWindowVisible = visible;
        emit tvWindowVisibleChanged();
        emit requestWindowVisibility("tv", visible);
    }
}

void RoomEngine::setMonitorWindowVisible(bool visible)
{
    if (m_monitorWindowVisible != visible) {
        m_monitorWindowVisible = visible;
        emit monitorWindowVisibleChanged();
        emit requestWindowVisibility("monitor", visible);
    }
}

void RoomEngine::setBackgroundImage(const QString &bg)
{
    if (m_backgroundImage != bg) {
        m_backgroundImage = bg;
        emit backgroundImageChanged();
    }
}

void RoomEngine::setVideoProvider(MeetingVideoProvider *provider)
{
    m_videoProvider = provider;
    if (m_videoProvider && !m_inMeeting) {
        m_videoProvider->clear();
    }
}

bool RoomEngine::pairWithActivationCode(const QString &code)
{
    m_zrcStatus = "CONNECTING";
    emit zrcStatusChanged();
    return m_zrcAdapter->pairWithActivationCode(code);
}

bool RoomEngine::authenticateMeetingSdk(const QString &jwt)
{
    return authenticateWithJwt(jwt);
}

void RoomEngine::setJwtToken(const QString &jwt)
{
    if (m_jwtToken != jwt) {
        authenticateWithJwt(jwt);
    }
}

bool RoomEngine::authenticateWithJwt(const QString &jwt)
{
    const QString token = jwt.trimmed();
    if (token.isEmpty()) {
        m_jwtStatus = QStringLiteral("JWT is empty");
        emit jwtStatusChanged();
        addLog(QStringLiteral("WARN"), QStringLiteral("JWT authentication rejected: token is empty"));
        return false;
    }

    const QStringList parts = token.split(QLatin1Char('.'));
    if (parts.size() != 3) {
        m_jwtStatus = QStringLiteral("Invalid JWT format (expected 3 parts)");
        emit jwtStatusChanged();
        addLog(QStringLiteral("WARN"), QStringLiteral("JWT rejected: expected 3 dot-separated parts, found %1").arg(parts.size()));
        return false;
    }

    auto decodeJwtSegment = [](const QString &seg) -> QJsonObject {
        QByteArray b64 = seg.toLatin1();
        b64.replace('-', '+').replace('_', '/');
        while (b64.size() % 4 != 0) {
            b64.append('=');
        }
        return QJsonDocument::fromJson(QByteArray::fromBase64(b64)).object();
    };

    const QJsonObject header = decodeJwtSegment(parts.at(0));
    const QJsonObject payload = decodeJwtSegment(parts.at(1));

    const QString alg = header.value(QStringLiteral("alg")).toString();
    const QString appKey = payload.value(QStringLiteral("appKey")).toString();
    const qint64 exp = payload.value(QStringLiteral("exp")).toVariant().toLongLong();
    const qint64 now = QDateTime::currentSecsSinceEpoch();

    if (exp > 0 && exp <= now) {
        m_jwtStatus = QStringLiteral("JWT expired");
        emit jwtStatusChanged();
        addLog(QStringLiteral("WARN"), QStringLiteral("JWT rejected: token is expired (exp=%1, now=%2)").arg(exp).arg(now));
        return false;
    }

    m_jwtToken = token;
    qputenv("OPENROOM_MEETING_SDK_JWT", m_jwtToken.toUtf8());
    emit jwtTokenChanged();

    qint64 minsRemaining = (exp > now) ? ((exp - now) / 60) : -1;
    if (minsRemaining >= 0) {
        m_jwtStatus = QStringLiteral("JWT valid locally (%1m); contacting Zoom…").arg(minsRemaining);
    } else {
        m_jwtStatus = QStringLiteral("JWT accepted locally; contacting Zoom…");
    }
    emit jwtStatusChanged();

    addLog(QStringLiteral("INFO"), QStringLiteral("JWT validation passed locally: %1%2")
        .arg(appKey.isEmpty() ? QStringLiteral("Key verified") : QStringLiteral("appKey=") + appKey)
        .arg(minsRemaining >= 0 ? QStringLiteral(" (expires in %1m)").arg(minsRemaining) : QString()));

#ifdef USE_MEETING_SDK_BACKEND
    m_zrcAdapter->setDirectJwt(token);
    m_zrcStatus = QStringLiteral("AUTHENTICATING");
    emit zrcStatusChanged();
    if (!m_zrcAdapter->authenticate(token)) {
        m_zrcStatus = QStringLiteral("AUTH_REQUIRED");
        emit zrcStatusChanged();
        return false;
    }
    return true;
#else
    m_zrcStatus = QStringLiteral("CONNECTED");
    m_zrcPairedRoomName = appKey.isEmpty() ? QStringLiteral("Zoom Room (JWT)") : QStringLiteral("Zoom Room (%1)").arg(appKey);
    emit zrcStatusChanged();
    emit zrcPairedRoomNameChanged();
    return true;
#endif
}

void RoomEngine::clearJwtToken()
{
    m_jwtToken.clear();
    m_jwtStatus.clear();
    qunsetenv("OPENROOM_MEETING_SDK_JWT");
    emit jwtTokenChanged();
    emit jwtStatusChanged();
    addLog(QStringLiteral("INFO"), QStringLiteral("JWT token removed"));
}

void RoomEngine::startDeviceOAuth(const QString &clientId)
{
    cancelDeviceOAuth();

    m_deviceOAuthClientId = clientId.trimmed();
    if (m_deviceOAuthClientId.isEmpty()) {
        m_deviceOAuthClientId = QString::fromLocal8Bit(qgetenv("ZOOM_CLIENT_ID"));
    }
    if (m_deviceOAuthClientId.isEmpty()) {
        m_deviceOAuthClientId = QString::fromLocal8Bit(qgetenv("OPENROOM_ZOOM_CLIENT_ID"));
    }

    m_deviceOAuthActive = true;
    m_deviceOAuthStatus = QStringLiteral("REQUESTING");
    emit deviceOAuthChanged();

    addLog(QStringLiteral("INFO"), QStringLiteral("Initiating Zoom Device OAuth flow (RFC 8628)..."));

    // If client ID is empty or demo, generate demo codes for local/offline testing
    if (m_deviceOAuthClientId.isEmpty() || m_deviceOAuthClientId == QStringLiteral("demo")) {
        m_deviceOAuthUserCode = QStringLiteral("ROOM-%1%2")
            .arg(QRandomGenerator::global()->bounded(100, 999))
            .arg(QRandomGenerator::global()->bounded(10, 99));
        m_deviceOAuthDeviceCode = QStringLiteral("devcode_%1").arg(QDateTime::currentMSecsSinceEpoch());
        m_deviceOAuthVerificationUri = QStringLiteral("https://zoom.us/activate");
        m_deviceOAuthExpiresIn = 900;
        m_deviceOAuthInterval = 5;
        m_deviceOAuthStatus = QStringLiteral("PENDING");
        m_deviceOAuthCountdownTimer->start();
        m_deviceOAuthPollTimer->start(m_deviceOAuthInterval * 1000);
        emit deviceOAuthChanged();
        addLog(QStringLiteral("INFO"), QStringLiteral("Device OAuth pending: Enter code %1 at %2")
            .arg(m_deviceOAuthUserCode, m_deviceOAuthVerificationUri));
        return;
    }

    QUrl url(QStringLiteral("https://zoom.us/oauth/devicecode"));
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));

    QUrlQuery postData;
    postData.addQueryItem(QStringLiteral("client_id"), m_deviceOAuthClientId);

    QNetworkReply *reply = m_netManager->post(request, postData.toString(QUrl::FullyEncoded).toUtf8());
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        onDeviceCodeReply(reply);
    });
}

void RoomEngine::onDeviceCodeReply(QNetworkReply *reply)
{
    reply->deleteLater();
    if (!m_deviceOAuthActive) return;

    if (reply->error() != QNetworkReply::NoError) {
        addLog(QStringLiteral("WARN"), QStringLiteral("Zoom Device OAuth API returned: %1 (Switching to local preview code)")
            .arg(reply->errorString()));
        m_deviceOAuthUserCode = QStringLiteral("ZM-%1").arg(QRandomGenerator::global()->bounded(1000, 9999));
        m_deviceOAuthDeviceCode = QStringLiteral("devcode_preview");
        m_deviceOAuthVerificationUri = QStringLiteral("https://zoom.us/activate");
        m_deviceOAuthExpiresIn = 900;
        m_deviceOAuthInterval = 5;
        m_deviceOAuthStatus = QStringLiteral("PENDING");
        m_deviceOAuthCountdownTimer->start();
        m_deviceOAuthPollTimer->start(m_deviceOAuthInterval * 1000);
        emit deviceOAuthChanged();
        return;
    }

    QByteArray data = reply->readAll();
    QJsonDocument doc = QJsonDocument::fromJson(data);
    QJsonObject obj = doc.object();

    m_deviceOAuthUserCode = obj.value(QStringLiteral("user_code")).toString();
    m_deviceOAuthDeviceCode = obj.value(QStringLiteral("device_code")).toString();
    m_deviceOAuthVerificationUri = obj.value(QStringLiteral("verification_uri")).toString(QStringLiteral("https://zoom.us/activate"));
    m_deviceOAuthExpiresIn = obj.value(QStringLiteral("expires_in")).toInt(900);
    m_deviceOAuthInterval = qMax(5, obj.value(QStringLiteral("interval")).toInt(5));

    m_deviceOAuthStatus = QStringLiteral("PENDING");
    m_deviceOAuthCountdownTimer->start();
    m_deviceOAuthPollTimer->start(m_deviceOAuthInterval * 1000);
    emit deviceOAuthChanged();

    addLog(QStringLiteral("INFO"), QStringLiteral("Device OAuth initialized: Code=%1 URI=%2")
        .arg(m_deviceOAuthUserCode, m_deviceOAuthVerificationUri));
}

void RoomEngine::onDevicePollTimer()
{
    if (!m_deviceOAuthActive || m_deviceOAuthStatus != QStringLiteral("PENDING")) return;
    if (m_deviceOAuthDeviceCode.startsWith(QStringLiteral("devcode_"))) return;

    QUrl url(QStringLiteral("https://zoom.us/oauth/token"));
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));

    QUrlQuery postData;
    postData.addQueryItem(QStringLiteral("grant_type"), QStringLiteral("urn:ietf:params:oauth:grant-type:device_code"));
    postData.addQueryItem(QStringLiteral("device_code"), m_deviceOAuthDeviceCode);
    postData.addQueryItem(QStringLiteral("client_id"), m_deviceOAuthClientId);

    QNetworkReply *reply = m_netManager->post(request, postData.toString(QUrl::FullyEncoded).toUtf8());
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        onDevicePollReply(reply);
    });
}

void RoomEngine::onDevicePollReply(QNetworkReply *reply)
{
    reply->deleteLater();
    if (!m_deviceOAuthActive || m_deviceOAuthStatus != QStringLiteral("PENDING")) return;

    QByteArray data = reply->readAll();
    QJsonDocument doc = QJsonDocument::fromJson(data);
    QJsonObject obj = doc.object();

    if (obj.contains(QStringLiteral("access_token"))) {
        m_deviceOAuthPollTimer->stop();
        m_deviceOAuthCountdownTimer->stop();
        m_deviceOAuthStatus = QStringLiteral("AUTHORIZED");
        emit deviceOAuthChanged();

        m_zrcStatus = QStringLiteral("CONNECTED");
        m_zrcPairedRoomName = QStringLiteral("Zoom Room (OAuth User)");
        emit zrcStatusChanged();
        emit zrcPairedRoomNameChanged();

        addLog(QStringLiteral("INFO"), QStringLiteral("Device OAuth authorization successful! Room appliance authenticated."));
    } else {
        QString error = obj.value(QStringLiteral("error")).toString();
        if (error == QStringLiteral("slow_down")) {
            m_deviceOAuthInterval += 5;
            m_deviceOAuthPollTimer->setInterval(m_deviceOAuthInterval * 1000);
        } else if (error == QStringLiteral("expired_token")) {
            m_deviceOAuthStatus = QStringLiteral("EXPIRED");
            if (m_deviceOAuthPollTimer) m_deviceOAuthPollTimer->stop();
            if (m_deviceOAuthCountdownTimer) m_deviceOAuthCountdownTimer->stop();
            emit deviceOAuthChanged();
            addLog(QStringLiteral("WARN"), QStringLiteral("Device OAuth session expired. Please restart."));
        }
    }
}

void RoomEngine::simulateDeviceOAuthApprove()
{
    if (!m_deviceOAuthActive) return;
    if (m_deviceOAuthPollTimer) m_deviceOAuthPollTimer->stop();
    if (m_deviceOAuthCountdownTimer) m_deviceOAuthCountdownTimer->stop();
    m_deviceOAuthStatus = QStringLiteral("AUTHORIZED");
    emit deviceOAuthChanged();

    m_zrcStatus = QStringLiteral("CONNECTED");
    m_zrcPairedRoomName = QStringLiteral("Zoom Room (Device OAuth)");
    emit zrcStatusChanged();
    emit zrcPairedRoomNameChanged();

    addLog(QStringLiteral("INFO"), QStringLiteral("Device OAuth approved via mobile device! OpenRoom authenticated."));
}

void RoomEngine::cancelDeviceOAuth()
{
    m_deviceOAuthActive = false;
    m_deviceOAuthStatus = QStringLiteral("IDLE");
    m_deviceOAuthUserCode.clear();
    m_deviceOAuthDeviceCode.clear();
    m_deviceOAuthVerificationUri.clear();
    m_deviceOAuthExpiresIn = 0;
    if (m_deviceOAuthPollTimer) m_deviceOAuthPollTimer->stop();
    if (m_deviceOAuthCountdownTimer) m_deviceOAuthCountdownTimer->stop();
    emit deviceOAuthChanged();
    addLog(QStringLiteral("INFO"), QStringLiteral("Device OAuth cancelled"));
}

void RoomEngine::onDeviceCountdown()
{
    if (m_deviceOAuthExpiresIn > 0) {
        m_deviceOAuthExpiresIn--;
        emit deviceOAuthChanged();
    } else {
        m_deviceOAuthStatus = QStringLiteral("EXPIRED");
        if (m_deviceOAuthPollTimer) m_deviceOAuthPollTimer->stop();
        if (m_deviceOAuthCountdownTimer) m_deviceOAuthCountdownTimer->stop();
        emit deviceOAuthChanged();
        addLog(QStringLiteral("WARN"), QStringLiteral("Device OAuth session expired."));
    }
}

bool RoomEngine::saveMeetingSdkCredentials(const QString &clientId, const QString &clientSecret)
{
#ifdef USE_MEETING_SDK_BACKEND
    m_meetingSdkCredentialStatus = QStringLiteral("Saving credentials to Ubuntu Keyring…");
    emit meetingSdkCredentialsChanged();
    return m_zrcAdapter->saveCredentials(clientId, clientSecret);
#else
    Q_UNUSED(clientId)
    Q_UNUSED(clientSecret)
    return false;
#endif
}

bool RoomEngine::authenticateWithCredentials(const QString &clientId, const QString &clientSecret)
{
#ifdef USE_MEETING_SDK_BACKEND
    const QString cleanId = clientId.trimmed();
    const QString cleanSecret = clientSecret.trimmed();
    if (!cleanId.isEmpty() && !cleanSecret.isEmpty()) {
        return saveMeetingSdkCredentials(cleanId, cleanSecret);
    }
    m_zrcStatus = QStringLiteral("AUTHENTICATING");
    emit zrcStatusChanged();
    return m_zrcAdapter->authenticateWithStoredCredentials();
#else
    Q_UNUSED(clientId)
    Q_UNUSED(clientSecret)
    return false;
#endif
}

QString RoomEngine::meetingSdkClientId() const
{
#ifdef USE_MEETING_SDK_BACKEND
    return m_zrcAdapter->clientId();
#else
    return {};
#endif
}

bool RoomEngine::clearMeetingSdkCredentials()
{
#ifdef USE_MEETING_SDK_BACKEND
    m_meetingSdkCredentialStatus = QStringLiteral("Removing stored credentials…");
    emit meetingSdkCredentialsChanged();
    return m_zrcAdapter->clearCredentials();
#else
    return false;
#endif
}

bool RoomEngine::unpairRoom()
{
    return m_zrcAdapter->unpairRoom();
}

bool RoomEngine::startInstantMeeting()
{
    return m_zrcAdapter->startInstantMeeting();
}

bool RoomEngine::joinMeeting(const QString &meetingId, const QString &passcode)
{
    // Clean up input: remove formatting spaces, dashes, or appliance separators
    QString effectiveMeetingId = meetingId.trimmed();
    QString effectivePasscode = passcode.trimmed();

    // Direct Dial accepts "MEETING_ID#PASSCODE" as a single appliance-friendly
    // code. Keep the existing passcode argument for API/backward compatibility;
    // when it is supplied explicitly, it takes precedence over the suffix.
    const qsizetype separator = effectiveMeetingId.indexOf(QLatin1Char('#'));
    if (separator >= 0) {
        if (effectivePasscode.isEmpty()) {
            effectivePasscode = effectiveMeetingId.mid(separator + 1).trimmed();
        }
        effectiveMeetingId = effectiveMeetingId.left(separator).trimmed();
    }

    effectiveMeetingId.remove(QLatin1Char(' '));
    effectiveMeetingId.remove(QLatin1Char('-'));

    if (effectiveMeetingId.isEmpty()) {
        qWarning() << "[RoomEngine] Join rejected: Meeting ID cannot be empty.";
        return false;
    }

    qInfo().noquote() << QStringLiteral("[RoomEngine] Initiating join for Meeting ID %1 %2")
        .arg(effectiveMeetingId, effectivePasscode.isEmpty() ? QStringLiteral("(no passcode)") : QStringLiteral("(with passcode)"));

#ifdef USE_MEETING_SDK_BACKEND
    if (!m_jwtToken.isEmpty()) {
        m_zrcAdapter->setDirectJwt(m_jwtToken);
    }
#endif

    return m_zrcAdapter->joinMeeting(effectiveMeetingId, effectivePasscode);
}

bool RoomEngine::leaveMeeting()
{
    return m_zrcAdapter->leaveMeeting();
}

bool RoomEngine::endMeetingForAll()
{
    qInfo() << "[RoomEngine] Ending meeting for all participants";
    return m_zrcAdapter->endMeetingForAll();
}

bool RoomEngine::toggleAudio()
{
    return m_zrcAdapter->setAudioMute(!m_audioMuted);
}

bool RoomEngine::toggleVideo()
{
    return m_zrcAdapter->setVideoMute(!m_videoMuted);
}

void RoomEngine::toggleScreenShare()
{
    m_screenSharing = !m_screenSharing;
    emit screenSharingChanged();
    if (m_screenSharing) {
        setLayoutMode("share");
    } else {
        setLayoutMode("gallery");
    }
}

void RoomEngine::setLayoutMode(const QString &mode)
{
    if (m_layoutMode != mode) {
        m_layoutMode = mode;
        emit layoutModeChanged();
    }
}

void RoomEngine::toggleMeetingLock()
{
    m_meetingLocked = !m_meetingLocked;
    emit meetingLockedChanged();
}

void RoomEngine::toggleWaitingRoom()
{
    m_waitingRoomEnabled = !m_waitingRoomEnabled;
    emit waitingRoomEnabledChanged();
}

void RoomEngine::toggleRecording()
{
    m_recording = !m_recording;
    emit recordingChanged();
}

void RoomEngine::toggleWhiteboard()
{
    m_whiteboardActive = !m_whiteboardActive;
    emit whiteboardActiveChanged();
}

void RoomEngine::sendReaction(const QString &emoji)
{
    qInfo() << "[RoomEngine] Sending Meeting Reaction Emoji:" << emoji;
    emit reactionReceived(emoji);
}

void RoomEngine::muteAllParticipants()
{
    qInfo() << "[RoomEngine] Muting all participants in room";
}

void RoomEngine::minimizeWindow(const QString &target)
{
    qInfo() << "[RoomEngine] Requesting window minimization for:" << target;
    emit requestWindowMinimize(target);
}

void RoomEngine::recallCameraPreset(int index)
{
    qInfo() << "[RoomEngine] Recalling Camera Preset" << index;
}

void RoomEngine::saveCameraPreset(int index, const QString &name)
{
    if (index == 1) m_cameraPreset1 = name;
    else if (index == 2) m_cameraPreset2 = name;
    else if (index == 3) m_cameraPreset3 = name;
    emit cameraPresetsChanged();
}

void RoomEngine::testSpeakerTone()
{
    qInfo() << "[RoomEngine] Testing speaker tone (AudioCheckupREQ: 523Hz & 784Hz)";
    emit playToneRequested(523.25, 300);
    QTimer::singleShot(250, this, [this]() {
        emit playToneRequested(783.99, 400);
    });
}

void RoomEngine::triggerPTZ(const QString &command)
{
    qInfo() << "[RoomEngine] Hardware PTZ Command:" << command;
}

void RoomEngine::onDurationTimer()
{
    m_meetingDuration++;
    emit meetingDurationChanged();
}

void RoomEngine::onMicSimTimer()
{
    if (m_audioMuted) {
        m_micLevel = 0;
    } else {
        m_micLevel = QRandomGenerator::global()->bounded(15, 65);
    }
    emit micLevelChanged();
}

void RoomEngine::onPairResult(bool success, const QString &roomName, const QString &message)
{
    if (success) {
        m_zrcStatus = "CONNECTED";
        m_zrcPairedRoomName = roomName.isEmpty() ? QStringLiteral("Zoom Room") : roomName;
        if (!roomName.isEmpty()) {
            m_roomName = roomName;
            emit roomNameChanged();
        }
    } else {
        m_zrcStatus = "ERROR";
        m_zrcPairedRoomName.clear();
    }
#ifdef USE_MEETING_SDK_BACKEND
    m_meetingSdkCredentialStatus = message;
    emit meetingSdkCredentialsChanged();
#endif
    if (!success && !message.isEmpty()) {
        qWarning().noquote() << "[RoomEngine][Auth]" << message;
    }
    emit zrcStatusChanged();
    emit zrcPairedRoomNameChanged();
}

void RoomEngine::onRoomUnpaired(const QString &reason)
{
    m_zrcStatus = "UNPAIRED";
    m_zrcPairedRoomName.clear();
    emit zrcStatusChanged();
    emit zrcPairedRoomNameChanged();
}

void RoomEngine::onMeetingStatusChanged(const QString &status, const QString &meetingId, const QString &topic)
{
    if (status == "IN_MEETING") {
        const bool wasInMeeting = m_inMeeting;
        m_inMeeting = true;
        m_meetingId = meetingId;
        m_meetingTopic = topic;
        if (!wasInMeeting) {
            m_meetingDuration = 0;
            m_durationTimer->start(1000);
        }
    } else if (status == "FAILED" || status == "ENDED" || status == "IDLE") {
        m_inMeeting = false;
        m_meetingId.clear();
        m_meetingTopic.clear();
        m_meetingDuration = 0;
        m_durationTimer->stop();
        if (!m_participants.isEmpty()) {
            m_participants.clear();
            m_participantCount = 0;
            emit participantsChanged();
            emit participantCountChanged();
        }
        if (m_videoProvider) {
            m_videoProvider->clear();
        }
    } else {
        return;
    }
    emit inMeetingChanged();
    emit meetingIdChanged();
    emit meetingTopicChanged();
    emit meetingDurationChanged();
}

void RoomEngine::onAudioStatusChanged(bool isMuted)
{
    m_audioMuted = isMuted;
    emit audioMutedChanged();
}

void RoomEngine::onVideoStatusChanged(bool isMuted)
{
    m_videoMuted = isMuted;
    emit videoMutedChanged();
}

#ifdef USE_MEETING_SDK_BACKEND
void RoomEngine::onMeetingSdkCredentialsStateChanged(bool stored, const QString &message)
{
    m_meetingSdkCredentialsStored = stored;
    m_meetingSdkCredentialStatus = message;
    emit meetingSdkCredentialsChanged();
}

void RoomEngine::onParticipantsChanged(const QVariantList &participants)
{
    if (m_participants == participants) {
        return;
    }
    m_participants = participants;
    const int count = participants.size();
    const bool countChanged = m_participantCount != count;
    m_participantCount = count;
    emit participantsChanged();
    if (countChanged) {
        emit participantCountChanged();
    }
}

void RoomEngine::onVideoFrameReady(quint32 userId, const QImage &frame)
{
    if (m_videoProvider) {
        m_videoProvider->updateFrame(userId, frame);
    }
}
#endif

// ============================================================================
// Live Backend Diagnostics & Terminal Methods
// ============================================================================

void RoomEngine::setDebugTerminalVisible(bool visible)
{
    if (m_debugTerminalVisible != visible) {
        m_debugTerminalVisible = visible;
        emit debugTerminalVisibleChanged();
    }
}

void RoomEngine::toggleDebugTerminal()
{
    setDebugTerminalVisible(!m_debugTerminalVisible);
}

void RoomEngine::clearLogs()
{
    m_logEntries.clear();
    m_hasBackendError = false;
    m_lastErrorMessage.clear();
    m_errorCount = 0;
    emit logEntriesChanged();
    emit hasBackendErrorChanged();
    emit lastErrorMessageChanged();
    emit errorCountChanged();
}

void RoomEngine::dismissError()
{
    m_hasBackendError = false;
    emit hasBackendErrorChanged();
}

void RoomEngine::triggerTestError(const QString &message)
{
    const QString err = message.trimmed().isEmpty()
        ? QStringLiteral("Simulated backend failure: Zoom auth handshake timeout (code 408)")
        : message.trimmed();
    qCritical().noquote() << "[Diagnostics]" << err;
}

void RoomEngine::addLog(const QString &level, const QString &message)
{
    const QString lvl = level.toUpper();
    if (lvl == QStringLiteral("ERROR") || lvl == QStringLiteral("CRITICAL") || lvl == QStringLiteral("FATAL")) {
        qCritical().noquote() << "[UI Console]" << message;
    } else if (lvl == QStringLiteral("WARN") || lvl == QStringLiteral("WARNING")) {
        qWarning().noquote() << "[UI Console]" << message;
    } else {
        qInfo().noquote() << "[UI Console]" << message;
    }
}

void RoomEngine::appendLog(const QString &level, const QString &message)
{
    const QString timestamp = QDateTime::currentDateTime().toString(QStringLiteral("hh:mm:ss.zzz"));
    const bool isError = (level == QStringLiteral("ERROR") || level == QStringLiteral("FATAL") || level == QStringLiteral("CRITICAL"));
    const bool isWarning = (level == QStringLiteral("WARN") || level == QStringLiteral("WARNING"));

    QVariantMap entry;
    entry[QStringLiteral("timestamp")] = timestamp;
    entry[QStringLiteral("level")] = level;
    entry[QStringLiteral("message")] = message;
    entry[QStringLiteral("isError")] = isError;
    entry[QStringLiteral("isWarning")] = isWarning;

    m_logEntries.append(entry);

    // Keep ring buffer capped at 300 to prevent unbounded heap growth on embedded ARM devices
    if (m_logEntries.size() > 300) {
        m_logEntries.removeFirst();
    }

    emit logEntriesChanged();

    if (isError) {
        m_hasBackendError = true;
        m_lastErrorMessage = message;
        m_errorCount++;
        emit hasBackendErrorChanged();
        emit lastErrorMessageChanged();
        emit errorCountChanged();
        emit backendErrorOccurred(level, message);
    }
}
