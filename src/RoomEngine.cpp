#include "RoomEngine.h"
#include "CSAPIServer.h"
#include "MeetingVideoProvider.h"
#include <QDebug>
#include <QRandomGenerator>
#ifdef USE_RTMS_SDK
#include "RtmsVideoSource.h"
#endif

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
    connect(m_zrcAdapter, &RoomBackendAdapter::meetingToolError, this, [this](const QString &message) {
        m_meetingToolError = message;
        emit meetingToolErrorChanged();
    });
    connect(m_zrcAdapter, &RoomBackendAdapter::chatMessagesChanged, this, [this](const QVariantList &messages) {
        m_chatMessages = messages;
        emit chatMessagesChanged();
    });
    connect(m_zrcAdapter, &RoomBackendAdapter::meetingToolsChanged, this, [this](bool sharing, bool locked, bool waiting) {
        if (m_screenSharing != sharing) { m_screenSharing = sharing; emit screenSharingChanged(); }
        if (m_meetingLocked != locked) { m_meetingLocked = locked; emit meetingLockedChanged(); }
        if (m_waitingRoomEnabled != waiting) { m_waitingRoomEnabled = waiting; emit waitingRoomEnabledChanged(); }
    });
    connect(m_zrcAdapter, &RoomBackendAdapter::credentialsStateChanged,
            this, &RoomEngine::onMeetingSdkCredentialsStateChanged);
    connect(m_zrcAdapter, &RoomBackendAdapter::oauthStateChanged,
            this, &RoomEngine::onOAuthStateChanged);
    connect(m_zrcAdapter, &RoomBackendAdapter::participantsChanged,
            this, &RoomEngine::onParticipantsChanged);
    connect(m_zrcAdapter, &RoomBackendAdapter::participantVideoStatusChanged,
            this, [this](const QString &message) {
        if (rtmsVideoEnabled()) return;
        m_participantVideoStatus = message;
        if (!message.isEmpty() && m_videoProvider) {
            m_videoProvider->clear();
        }
        emit participantVideoStatusChanged();
    });
    connect(m_zrcAdapter, &RoomBackendAdapter::videoFrameReady,
            this, &RoomEngine::onVideoFrameReady);
    connect(m_zrcAdapter, &RoomBackendAdapter::videoFrameRemoved, this, [this](quint32 userId) {
        if (m_videoProvider && !rtmsVideoEnabled()) m_videoProvider->removeFrame(userId);
    });
#endif
#ifdef USE_RTMS_SDK
    if (rtmsVideoEnabled()) {
        m_rtmsSource = new RtmsVideoSource(this);
        connect(m_rtmsSource, &RtmsVideoSource::frameReady, this, [this](const QImage &image) {
            if (m_videoProvider && m_inMeeting) m_videoProvider->updateFrame(1, image);
        });
        connect(m_rtmsSource, &RtmsVideoSource::frameCleared, this, [this]() {
            if (m_videoProvider) m_videoProvider->clear();
        });
    }
#endif
}

RoomEngine::~RoomEngine()
{
#ifdef USE_RTMS_SDK
    if (m_rtmsSource) m_rtmsSource->stop();
#endif
    if (m_durationTimer) m_durationTimer->stop();
    if (m_micTimer) m_micTimer->stop();
}

bool RoomEngine::rtmsVideoEnabled() const
{
    return qEnvironmentVariable("OPENROOM_VIDEO_SOURCE") == QStringLiteral("rtms");
}

QObject *RoomEngine::rtmsVideoSource() const
{
#ifdef USE_RTMS_SDK
    return m_rtmsSource;
#else
    return nullptr;
#endif
}

bool RoomEngine::initialize()
{
    if (rtmsVideoEnabled()) {
#if !defined(USE_RTMS_SDK) || !defined(USE_MEETING_SDK_BACKEND)
        qCritical() << "[RTMS] Use a MEETING backend build with OPENROOM_ENABLE_RTMS=ON, or run openroom_rtms_preview.";
        return false;
#endif
    }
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

bool RoomEngine::saveOAuthCredentials(const QString &publicClientId)
{
#ifdef USE_MEETING_SDK_BACKEND
    m_oauthStatus = QStringLiteral("Saving Public Client ID…");
    emit oauthStateChanged();
    return m_zrcAdapter->saveOAuthCredentials(publicClientId);
#else
    Q_UNUSED(publicClientId)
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

bool RoomEngine::startOAuthAuthorization()
{
#ifdef USE_MEETING_SDK_BACKEND
    return m_zrcAdapter->startOAuthAuthorization();
#else
    return false;
#endif
}

void RoomEngine::cancelOAuthAuthorization(const QString &reason)
{
#ifdef USE_MEETING_SDK_BACKEND
    m_zrcAdapter->cancelOAuthAuthorization(reason);
#else
    Q_UNUSED(reason)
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
#ifdef USE_MEETING_SDK_BACKEND
    m_zrcAdapter->performMeetingTool(m_screenSharing ? "stopShare" : "startShare");
    return;
#endif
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
#ifdef USE_MEETING_SDK_BACKEND
    m_zrcAdapter->performMeetingTool(m_meetingLocked ? "unlock" : "lock");
    return;
#endif
    m_meetingLocked = !m_meetingLocked;
    emit meetingLockedChanged();
}

void RoomEngine::toggleWaitingRoom()
{
#ifdef USE_MEETING_SDK_BACKEND
    m_zrcAdapter->performMeetingTool(m_waitingRoomEnabled ? "disableWaiting" : "enableWaiting");
    return;
#endif
    m_waitingRoomEnabled = !m_waitingRoomEnabled;
    emit waitingRoomEnabledChanged();
}

void RoomEngine::toggleRecording()
{
    m_recording = !m_recording;
    emit recordingChanged();
}

void RoomEngine::sendReaction(const QString &emoji)
{
    qInfo() << "[RoomEngine] Sending Meeting Reaction Emoji:" << emoji;
    emit reactionReceived(emoji);
}

void RoomEngine::muteAllParticipants()
{
#ifdef USE_MEETING_SDK_BACKEND
    m_zrcAdapter->performMeetingTool("muteAll");
    return;
#endif
    qInfo() << "[RoomEngine] Muting all participants in room";
}

bool RoomEngine::hostToolsAvailable() const
{
    for (const auto &entry : m_participants) {
        const auto person = entry.toMap();
        if (person.value("isSelf").toBool()) {
            const auto role = person.value("role").toString();
            return role == "Host" || role == "Co-host";
        }
    }
    return false;
}

bool RoomEngine::sendChatMessage(const QString &text)
{
#ifdef USE_MEETING_SDK_BACKEND
    return m_zrcAdapter->sendChatMessage(text);
#else
    Q_UNUSED(text)
    m_meetingToolError = "Meeting chat is unavailable with this controller.";
    emit meetingToolErrorChanged();
    return false;
#endif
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
#ifdef USE_RTMS_SDK
            if (m_rtmsSource)
                m_rtmsSource->start(qEnvironmentVariable("OPENROOM_RTMS_SESSION_FILE"), meetingId);
#endif
        }
    } else if (status == "FAILED" || status == "ENDED" || status == "IDLE") {
#ifdef USE_RTMS_SDK
        if (m_rtmsSource) m_rtmsSource->stop();
#endif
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
    if (rtmsVideoEnabled()) return;
    if (m_videoProvider && m_inMeeting && m_participantVideoStatus.isEmpty()) {
        m_videoProvider->updateFrame(userId, frame);
    }
}
#endif
