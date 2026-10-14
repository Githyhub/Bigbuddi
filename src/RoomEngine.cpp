#include "RoomEngine.h"
#include "CSAPIServer.h"
#include "MeetingVideoProvider.h"
#include <QDebug>
#include <QRandomGenerator>

RoomEngine::RoomEngine(QObject *parent)
    : QObject(parent)
    , m_ipAddress(detectLocalIP())
{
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
    connect(m_zrcAdapter, &RoomBackendAdapter::oauthStateChanged,
            this, &RoomEngine::onOAuthStateChanged);
    connect(m_zrcAdapter, &RoomBackendAdapter::participantsChanged,
            this, &RoomEngine::onParticipantsChanged);
    connect(m_zrcAdapter, &RoomBackendAdapter::participantVideoStatusChanged,
            this, [this](const QString &message) {
        m_participantVideoStatus = message;
        if (!message.isEmpty() && m_videoProvider) {
            m_videoProvider->clear();
        }
        emit participantVideoStatusChanged();
    });
    connect(m_zrcAdapter, &RoomBackendAdapter::videoFrameReady,
            this, &RoomEngine::onVideoFrameReady, Qt::QueuedConnection);
#endif
}

RoomEngine::~RoomEngine()
{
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
        qCritical() << "[RoomEngine] ZR-CSAPI server initialization failed";
        m_zrcAdapter->shutdown();
        return false;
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
#ifdef USE_MEETING_SDK_BACKEND
    if (jwt.trimmed().isEmpty()) {
        return false;
    }
    m_zrcStatus = QStringLiteral("AUTHENTICATING");
    emit zrcStatusChanged();
    if (!m_zrcAdapter->authenticate(jwt)) {
        m_zrcStatus = QStringLiteral("AUTH_REQUIRED");
        emit zrcStatusChanged();
        return false;
    }
    return true;
#else
    Q_UNUSED(jwt)
    return false;
#endif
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

bool RoomEngine::saveOAuthCredentials(const QString &clientId, const QString &clientSecret)
{
#ifdef USE_MEETING_SDK_BACKEND
    m_oauthStatus = QStringLiteral("Saving OAuth credentials to Ubuntu Keyring…");
    emit oauthStateChanged();
    return m_zrcAdapter->saveOAuthCredentials(clientId, clientSecret);
#else
    Q_UNUSED(clientId)
    Q_UNUSED(clientSecret)
    return false;
#endif
}

bool RoomEngine::clearOAuthCredentials()
{
#ifdef USE_MEETING_SDK_BACKEND
    return m_zrcAdapter->clearOAuthCredentials();
#else
    return false;
#endif
}

bool RoomEngine::startOAuthDeviceAuthorization()
{
#ifdef USE_MEETING_SDK_BACKEND
    return m_zrcAdapter->startOAuthDeviceAuthorization();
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
    qInfo() << "[RoomEngine][Join] UI/API join requested; meeting ID and passcode are redacted.";
    QString effectiveMeetingId = meetingId.trimmed();
    QString effectivePasscode = passcode;

    // Direct Dial accepts "MEETING_ID#PASSCODE" as a single appliance-friendly
    // code. Keep the existing passcode argument for API/backward compatibility;
    // when it is supplied explicitly, it takes precedence over the suffix.
    const qsizetype separator = effectiveMeetingId.indexOf(QLatin1Char('#'));
    if (separator >= 0) {
        if (effectivePasscode.isEmpty()) {
            effectivePasscode = effectiveMeetingId.mid(separator + 1);
        }
        effectiveMeetingId = effectiveMeetingId.left(separator).trimmed();
    }

    const bool accepted = m_zrcAdapter->joinMeeting(effectiveMeetingId, effectivePasscode);
    qInfo() << "[RoomEngine][Join] Backend accepted request:" << accepted
            << "(acceptance is not confirmation of joining).";
    return accepted;
}

bool RoomEngine::leaveMeeting()
{
    qInfo() << "[RoomEngine] Leave meeting requested.";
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
    qInfo().noquote() << "[RoomEngine] Meeting state update:" << status;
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

void RoomEngine::onOAuthStateChanged(bool configured,
                                     bool authorized,
                                     const QString &message,
                                     const QString &verificationUrl,
                                     const QString &userCode)
{
    m_oauthCredentialsStored = configured;
    m_oauthAuthorized = authorized;
    m_oauthStatus = message;
    m_oauthVerificationUrl = verificationUrl;
    m_oauthUserCode = userCode;
    emit oauthStateChanged();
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
    if (m_videoProvider && m_inMeeting && m_participantVideoStatus.isEmpty()) {
        m_videoProvider->updateFrame(userId, frame);
    }
}
#endif
