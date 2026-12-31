#include "ZRCSDKAdapter.h"
#include <QDebug>
#include <QDateTime>
#include <QDir>
#include <QCryptographicHash>
#include <QNetworkInterface>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QSysInfo>

#ifdef USE_NATIVE_ZRC_LIB

namespace {
bool sdkSucceeded(ZRCSDKError error)
{
    return error == ZRCSDKERR_SUCCESS;
}
}

class ZRCSDKAdapter::OpenRoomZRCSDKSink : public IZRCSDKSink
{
public:
    explicit OpenRoomZRCSDKSink(ZRCSDKAdapter *adapter) : m_adapter(adapter) {}

    std::string OnGetDeviceManufacturer() override { return m_adapter->m_deviceManufacturer.toStdString(); }
    std::string OnGetDeviceModel() override { return m_adapter->m_deviceModel.toStdString(); }
    std::string OnGetDeviceSerialNumber() override { return m_adapter->m_deviceSerial.toStdString(); }
    std::string OnGetDeviceMacAddress() override { return m_adapter->m_deviceMac.toStdString(); }
    std::string OnGetDeviceIP() override { return m_adapter->m_deviceIp.toStdString(); }
    std::string OnGetFirmwareVersion() override { return m_adapter->m_appVersion.toStdString(); }
    std::string OnGetAppName() override { return m_adapter->m_appName.toStdString(); }
    std::string OnGetAppVersion() override { return m_adapter->m_appVersion.toStdString(); }
    std::string OnGetAppDeveloper() override { return "Bigbuddi Team"; }
    std::string OnGetAppContact() override { return "support@openroom.org"; }
    std::string OnGetAppContentDirPath() override {
        // Keep the existing controller data path across the app rename.
        const QString path = QDir(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation))
                                 .filePath(QStringLiteral("ZoomLab/Zoombuddi"));
        QDir().mkpath(path);
        return path.toStdString();
    }
    bool OnPromptToInputUserNamePasswordForProxyServer(const std::string&, uint32_t, const std::string&) override {
        return false;
    }

private:
    ZRCSDKAdapter *m_adapter;
};

class ZRCSDKAdapter::OpenRoomZoomRoomsServiceSink : public IZoomRoomsServiceSink
{
public:
    explicit OpenRoomZoomRoomsServiceSink(ZRCSDKAdapter *adapter) : m_adapter(adapter) {}

    void OnPairRoomResult(int32_t result) override {
        qInfo() << "[ZRC SDK Callback] OnPairRoomResult:" << result;
        m_adapter->handlePairRoomResult(result);
    }

    void OnRoomUnpairedReason(RoomUnpairedReason reason) override {
        qInfo() << "[ZRC SDK Callback] OnRoomUnpairedReason:" << static_cast<int>(reason);
        m_adapter->roomUnpaired(QString("Unpaired by Zoom Room (code: %1)").arg(static_cast<int>(reason)));
    }

private:
    ZRCSDKAdapter *m_adapter;
};

class ZRCSDKAdapter::OpenRoomPreMeetingServiceSink : public IPreMeetingServiceSink
{
public:
    explicit OpenRoomPreMeetingServiceSink(ZRCSDKAdapter *adapter) : m_adapter(adapter) {}

    void OnZRConnectionStateChanged(ConnectionState connectionState) override {
        qInfo() << "[ZRC SDK Callback] OnZRConnectionStateChanged:" << static_cast<int>(connectionState);
        m_adapter->handleZRConnectionStateChanged(static_cast<int>(connectionState));
    }

    void OnShutdownOSNot(bool restartOS) override {
        qInfo() << "[ZRC SDK Callback] OnShutdownOSNot. Restart:" << restartOS;
    }

    void OnZRWarningNotification(const ZRWarningInfo& warningInfo) override {
        qInfo() << "[ZRC SDK Callback] OnZRWarningNotification:" << QString::fromStdString(warningInfo.warningID);
    }

private:
    ZRCSDKAdapter *m_adapter;
};

class ZRCSDKAdapter::OpenRoomMeetingServiceSink : public IMeetingServiceSink
{
public:
    explicit OpenRoomMeetingServiceSink(ZRCSDKAdapter *adapter) : m_adapter(adapter) {}

    void OnStartMeetingResult(int32_t) override {}
    void OnStartPmiResult(int32_t, const std::string&, MeetingType) override {}
    void OnStartPmiNotification(bool) override {}
    void OnUpdateMeetingStatus(MeetingStatus status) override
    {
        m_adapter->handleUpdateMeetingStatus(static_cast<int>(status));
    }
    void OnConfReadyNotification() override {}
    void OnUpdateMeetingInfoNotification(const MeetingInfo& info) override
    {
        const std::string& identifier = info.meetingNumber.empty() ? info.meetingID : info.meetingNumber;
        m_adapter->handleUpdateMeetingInfo(QString::fromStdString(identifier),
                                           QString::fromStdString(info.meetingName));
    }
    void OnExitMeetingNotification(int32_t result, ExitMeetingReason) override
    {
        if (result == 0) {
            m_adapter->handleUpdateMeetingStatus(static_cast<int>(MeetingStatusNotInMeeting));
        }
    }
    void OnMeetingErrorNotification(const MeetingErrorInfo& errorInfo) override
    {
        qWarning() << "[ZRC SDK Callback] Meeting error:" << errorInfo.errorCode;
        m_adapter->handleUpdateMeetingStatus(static_cast<int>(MeetingStatusNotInMeeting));
    }
    void OnMeetingEndedNotification(const MeetingErrorInfo&) override
    {
        m_adapter->handleUpdateMeetingStatus(static_cast<int>(MeetingStatusNotInMeeting));
    }
    void OnReceiveMeetingInviteNotification(const MeetingInvitationInfo&) override {}
    void OnAnswerMeetingInviteResponse(int32_t, const MeetingInvitationInfo&, bool) override {}
    void OnTreatedMeetingInviteNotification(const MeetingInvitationInfo&, bool) override {}
    void OnStartMeetingWithHostKeyResult(int32_t) override {}
    void OnUpdateDataCenterRegionNotification(const DataCenterRegion&) override {}
    void OnUpdateE2ESecurityCode(const E2ESecurityCode&) override {}
    void OnBandwidthLimitNotification(const BandwidthLimitInfo&) override {}
    void OnSendMeetingInviteEmailNotification(int32_t) override {}
    void OnSetRoomTempDisplayNameNotification(bool) override {}
    void OnMeetingNeedsPasswordNotification(bool showPasswordDialog,
                                            bool wrongAndRetry,
                                            const ConfDeviceLockStatus&) override
    {
        if (showPasswordDialog) {
            m_adapter->handleMeetingPasswordRequest(wrongAndRetry);
        }
    }
    void OnConfDeviceLockStatusNotification(const ConfDeviceLockStatus&) override {}
    void OnJBHWaitingHostNotification(bool, WaitingHostReason) override {}
    void OnE2eeMeetingStatusNotification(const E2eeMeetingStatus&) override {}
    void OnMeshInfoNotification(const MeshInfoNotification&) override {}
    void OnMeetingWillStopAutomatically() override {}
    void OnExtendMeetingResult(int32_t) override {}
    void OnConfirmPersonalLink(const std::string&) override {}

private:
    ZRCSDKAdapter *m_adapter;
};

class ZRCSDKAdapter::OpenRoomMeetingAudioHelperSink : public IMeetingAudioHelperSink
{
public:
    explicit OpenRoomMeetingAudioHelperSink(ZRCSDKAdapter *adapter) : m_adapter(adapter) {}

    void OnUpdateMyAudioStatus(const AudioStatus& status) override
    {
        m_adapter->handleUpdateAudioStatus(status.isMuted);
    }
    void OnMuteUserAudioNotification(int32_t, const AudioStatus&) override {}
    void OnMuteOnEntryNotification(bool) override {}
    void OnAskUnmuteAudioByHostNotification(bool, AskUnmuteAudioByHostType) override {}
    void OnAllowAttendeesUnmuteThemselvesNotification(bool) override {}
    void OnEnablePlayJoinOrLeaveChimeNotification(bool) override {}
    void OnUpdateAudioTroubleShootingStatus(const AudioTroubleShootingStatus&) override {}
    void OnFEACApproveNotification(int32_t, const std::string&) override {}
    void OnFEACDeclineNotification(int32_t, const std::string&) override {}
    void OnFEACTakeOverNotification(int32_t, const std::string&, int32_t, const std::string&) override {}
    void OnFEACMicListChangedNotification(int32_t, const std::vector<FarEndAudioDeviceInfo>&) override {}
    void OnFEACSpeakerListChangedNotification(int32_t, const std::vector<FarEndAudioDeviceInfo>&) override {}
    void OnFEACMuteStateChangedNotification(int32_t, bool) override {}
    void OnFEACUnmuteDisabledByHostNotification(int32_t) override {}
    void OnFEACRequestNotification(int32_t, const std::string&) override {}
    void OnFEACGiveUpNotification(int32_t, const std::string&) override {}
    void OnFEACApproveControlRequestNotification(int32_t) override {}
    void OnFEACDeclineControlRequestNotification(int32_t) override {}

private:
    ZRCSDKAdapter *m_adapter;
};

class ZRCSDKAdapter::OpenRoomMeetingVideoHelperSink : public IMeetingVideoHelperSink
{
public:
    explicit OpenRoomMeetingVideoHelperSink(ZRCSDKAdapter *adapter) : m_adapter(adapter) {}

    void OnUpdateMyVideoNotification(const VideoStatus& status) override
    {
        m_adapter->handleUpdateVideoStatus(!status.sending);
    }
    void OnMuteUserVideoNotification(int32_t, const VideoStatus&) override {}
    void OnAskStartVideoByHostNotification(int32_t) override {}
    void OnUpdateScreenStatusForPinNotification(const std::vector<ScreenStatusForPin>&,
                                                PinShareWarningType) override {}
    void OnSpotlightStatusNotification(const SpotlightStatus&) override {}
    void OnUpdateAllowAttendeesStartVideo(bool) override {}
    void OnMyVideoSettingsNotification(const MyVideoSettings&) override {}
    void OnMyMeetingVideoSettingsNotification(const MyMeetingVideoSettings&) override {}

private:
    ZRCSDKAdapter *m_adapter;
};

#endif

ZRCSDKAdapter::ZRCSDKAdapter(QObject *parent)
    : QObject(parent)
{
    const QByteArray machineId = QSysInfo::machineUniqueId();
    if (!machineId.isEmpty()) {
        m_deviceSerial = QString::fromLatin1(
            QCryptographicHash::hash(machineId, QCryptographicHash::Sha256).toHex().left(16).toUpper());
    }
    if (!QSysInfo::prettyProductName().isEmpty()) {
        m_deviceModel = QString("Bigbuddi on %1").arg(QSysInfo::prettyProductName());
    }

    const auto interfaces = QNetworkInterface::allInterfaces();
    for (const QNetworkInterface &networkInterface : interfaces) {
        const auto flags = networkInterface.flags();
        if (!flags.testFlag(QNetworkInterface::IsUp)
            || !flags.testFlag(QNetworkInterface::IsRunning)
            || flags.testFlag(QNetworkInterface::IsLoopBack)) {
            continue;
        }
        if (!networkInterface.hardwareAddress().isEmpty()) {
            m_deviceMac = networkInterface.hardwareAddress();
        }
        for (const QNetworkAddressEntry &entry : networkInterface.addressEntries()) {
            if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol && !entry.ip().isLoopback()) {
                m_deviceIp = entry.ip().toString();
                break;
            }
        }
        if (m_deviceIp != "127.0.0.1") {
            break;
        }
    }

    m_heartbeatTimer = new QTimer(this);
    connect(m_heartbeatTimer, &QTimer::timeout, this, &ZRCSDKAdapter::onHeartbeatTimer);
}

ZRCSDKAdapter::~ZRCSDKAdapter()
{
    shutdown();
}

bool ZRCSDKAdapter::initialize()
{
    if (m_initialized) {
        return true;
    }

#ifdef USE_NATIVE_ZRC_LIB
    qInfo() << "[ZRCSDKAdapter] Initializing native Zoom Rooms Controller SDK (libZRCSdk.so ARM64)...";
    m_sdkSink = std::make_unique<OpenRoomZRCSDKSink>(this);
    m_sdk = IZRCSDK::CreateInstance(m_sdkSink.get());
    if (!m_sdk) {
        qCritical() << "[ZRCSDKAdapter] Failed to create IZRCSDK instance";
        emit sdkInitialized(false);
        return false;
    }

    const QString webDomain = qEnvironmentVariable("OPENROOM_ZOOM_WEB_DOMAIN").trimmed();
    if (!webDomain.isEmpty() && !sdkSucceeded(m_sdk->InitWebDomain(webDomain.toStdString()))) {
        qCritical() << "[ZRCSDKAdapter] InitWebDomain failed for" << webDomain;
        shutdown();
        emit sdkInitialized(false);
        return false;
    }

    m_roomService = m_sdk->CreateZoomRoomsService();
    if (!m_roomService) {
        qCritical() << "[ZRCSDKAdapter] CreateZoomRoomsService failed";
        shutdown();
        emit sdkInitialized(false);
        return false;
    }

    m_roomSink = std::make_unique<OpenRoomZoomRoomsServiceSink>(this);
    if (!sdkSucceeded(m_roomService->RegisterSink(m_roomSink.get()))) {
        qCritical() << "[ZRCSDKAdapter] Failed to register IZoomRoomsServiceSink";
        shutdown();
        emit sdkInitialized(false);
        return false;
    }

    m_preMeetingService = m_roomService->GetPreMeetingService();
    m_meetingService = m_roomService->GetMeetingService();
    if (!m_preMeetingService || !m_meetingService) {
        qCritical() << "[ZRCSDKAdapter] Required pre-meeting or meeting service is unavailable";
        shutdown();
        emit sdkInitialized(false);
        return false;
    }

    m_preMeetingSink = std::make_unique<OpenRoomPreMeetingServiceSink>(this);
    m_meetingSink = std::make_unique<OpenRoomMeetingServiceSink>(this);
    if (!sdkSucceeded(m_preMeetingService->RegisterSink(m_preMeetingSink.get()))
        || !sdkSucceeded(m_meetingService->RegisterSink(m_meetingSink.get()))) {
        qCritical() << "[ZRCSDKAdapter] Failed to register a required service sink";
        shutdown();
        emit sdkInitialized(false);
        return false;
    }

    m_meetingAudioHelper = m_meetingService->GetMeetingAudioHelper();
    m_meetingVideoHelper = m_meetingService->GetMeetingVideoHelper();
    if (!m_meetingAudioHelper || !m_meetingVideoHelper) {
        qCritical() << "[ZRCSDKAdapter] Required meeting audio or video helper is unavailable";
        shutdown();
        emit sdkInitialized(false);
        return false;
    }

    m_audioSink = std::make_unique<OpenRoomMeetingAudioHelperSink>(this);
    m_videoSink = std::make_unique<OpenRoomMeetingVideoHelperSink>(this);
    if (!sdkSucceeded(m_meetingAudioHelper->RegisterSink(m_audioSink.get()))
        || !sdkSucceeded(m_meetingVideoHelper->RegisterSink(m_videoSink.get()))) {
        qCritical() << "[ZRCSDKAdapter] Failed to register an AV helper sink";
        shutdown();
        emit sdkInitialized(false);
        return false;
    }

    m_initialized = true;
    m_heartbeatTimer->start(150); // Required 150ms event loop trigger for Linux ZRC SDK
    emit sdkInitialized(true);
    return true;
#else
    qInfo() << "[ZRCSDKAdapter] Initializing Zoom Rooms Controller SDK (x86_64 Emulation Mode adhering to official workflow)...";
    m_initialized = true;
    m_heartbeatTimer->start(150);
    emit sdkInitialized(true);
    return true;
#endif
}

void ZRCSDKAdapter::shutdown()
{
    if (m_heartbeatTimer && m_heartbeatTimer->isActive()) {
        m_heartbeatTimer->stop();
    }
#ifdef USE_NATIVE_ZRC_LIB
    if (m_meetingVideoHelper && m_videoSink) {
        m_meetingVideoHelper->DeregisterSink(m_videoSink.get());
    }
    if (m_meetingAudioHelper && m_audioSink) {
        m_meetingAudioHelper->DeregisterSink(m_audioSink.get());
    }
    if (m_meetingService && m_meetingSink) {
        m_meetingService->DeregisterSink(m_meetingSink.get());
    }
    if (m_preMeetingService && m_preMeetingSink) {
        m_preMeetingService->DeregisterSink(m_preMeetingSink.get());
    }
    if (m_roomService && m_roomSink) {
        m_roomService->DeregisterSink(m_roomSink.get());
    }
    if (m_sdk) {
        m_sdk->ForceFlushLog();
        IZRCSDK::DestroyInstance();
        m_sdk = nullptr;
    }
    m_meetingVideoHelper = nullptr;
    m_meetingAudioHelper = nullptr;
    m_meetingService = nullptr;
    m_preMeetingService = nullptr;
    m_roomService = nullptr;
    m_videoSink.reset();
    m_audioSink.reset();
    m_meetingSink.reset();
    m_preMeetingSink.reset();
    m_roomSink.reset();
    m_sdkSink.reset();
#endif
    m_initialized = false;
    m_isPaired = false;
    m_inMeeting = false;
}

void ZRCSDKAdapter::onHeartbeatTimer()
{
#ifdef USE_NATIVE_ZRC_LIB
    if (m_sdk) {
        m_sdk->HeartBeat();
    }
#endif
}

bool ZRCSDKAdapter::pairWithActivationCode(const QString &activationCode)
{
    QString cleaned = activationCode.trimmed();
    cleaned.remove('-');
    cleaned.remove(' ');
    qInfo() << "[ZRCSDKAdapter] PairRoomWithActivationCode requested";

    static const QRegularExpression activationCodePattern(QStringLiteral("^[A-Za-z0-9]{16}$"));
    if (!activationCodePattern.match(cleaned).hasMatch()) {
        emit pairResult(false, "", "Invalid activation code (expected 16 letters or digits)");
        return false;
    }

#ifdef USE_NATIVE_ZRC_LIB
    if (!m_roomService) {
        emit pairResult(false, "", "Zoom Rooms service is not initialized");
        return false;
    }
    m_pairedRoomName = "Zoom Room";
    const ZRCSDKError result = m_roomService->PairRoomWithActivationCode(cleaned.toStdString());
    if (!sdkSucceeded(result)) {
        emit pairResult(false, "", QString("Pairing request failed with SDK error %1").arg(static_cast<int>(result)));
        return false;
    }
    return true;
#else
    // Emulate the official Zoom Rooms Controller SDK asynchronous sequence:
    // 1. ZRC SDK initiates connection -> ConnectionStateEstablished (0)
    // 2. Cloud registers pairing -> OnPairRoomResult(0)
    // 3. Zoom Room verifies third-party controller -> ConnectionStateConnected (1)
    m_pairedRoomName = QString("ZoomRoom2 (ZRC-%1)").arg(cleaned.right(4).toUpper());

    QTimer::singleShot(150, this, [this]() {
        qInfo() << "[ZRCSDK Workflow] Dispatching OnZRConnectionStateChanged(ConnectionStateEstablished)";
        handleZRConnectionStateChanged(0); // Established
    });

    QTimer::singleShot(350, this, [this]() {
        qInfo() << "[ZRCSDK Workflow] Dispatching OnPairRoomResult(0 - SUCCESS)";
        handlePairRoomResult(0);
    });

    QTimer::singleShot(600, this, [this]() {
        qInfo() << "[ZRCSDK Workflow] Dispatching OnZRConnectionStateChanged(ConnectionStateConnected)";
        handleZRConnectionStateChanged(1); // Connected & Verified
    });

    return true;
#endif
}

void ZRCSDKAdapter::handleZRConnectionStateChanged(int state)
{
    emit connectionStateChanged(state);
    if (state == 1) { // ConnectionStateConnected
        m_isPaired = true;
        emit pairResult(true, m_pairedRoomName, "Connected and verified by Zoom Room");
    } else if (state == 2) { // ConnectionStateDisconnected
        m_isPaired = false;
        m_pairedRoomName.clear();
        emit roomUnpaired("Disconnected from Zoom Room");
    }
}

void ZRCSDKAdapter::handlePairRoomResult(int result)
{
    if (result != 0) {
        m_isPaired = false;
        emit pairResult(false, "", QString("Pairing failed with Zoom code %1").arg(result));
    }
}

void ZRCSDKAdapter::handleUpdateMeetingStatus(int meetingStatus)
{
#ifdef USE_NATIVE_ZRC_LIB
    if (meetingStatus == static_cast<int>(MeetingStatusInMeeting)) {
        m_inMeeting = true;
        if (m_meetingService) {
            MeetingInfo info;
            if (sdkSucceeded(m_meetingService->GetMeetingInfo(info))) {
                const std::string& identifier = info.meetingNumber.empty() ? info.meetingID : info.meetingNumber;
                handleUpdateMeetingInfo(QString::fromStdString(identifier),
                                        QString::fromStdString(info.meetingName));
            }
        }
        emit meetingStatusChanged("IN_MEETING", m_currentMeetingId, m_currentMeetingTopic);
    } else if (meetingStatus == static_cast<int>(MeetingStatusConnectingToMeeting)) {
        emit meetingStatusChanged("CONNECTING", m_currentMeetingId, m_currentMeetingTopic);
    } else {
        m_inMeeting = false;
        m_pendingPasscode.clear();
        m_currentMeetingId.clear();
        m_currentMeetingTopic.clear();
        emit meetingStatusChanged("IDLE", "", "");
    }
#else
    Q_UNUSED(meetingStatus)
#endif
}

void ZRCSDKAdapter::handleUpdateMeetingInfo(const QString &meetingId, const QString &topic)
{
    if (!meetingId.isEmpty()) {
        m_currentMeetingId = meetingId;
    }
    if (!topic.isEmpty()) {
        m_currentMeetingTopic = topic;
    }
    if (m_inMeeting) {
        emit meetingStatusChanged("IN_MEETING", m_currentMeetingId, m_currentMeetingTopic);
    }
}

void ZRCSDKAdapter::handleMeetingPasswordRequest(bool wrongAndRetry)
{
#ifdef USE_NATIVE_ZRC_LIB
    if (!m_meetingService || m_pendingPasscode.isEmpty()) {
        qWarning() << "[ZRCSDKAdapter] Meeting requires a passcode, but none is available";
        return;
    }
    if (wrongAndRetry) {
        qWarning() << "[ZRCSDKAdapter] Zoom Room rejected the supplied meeting passcode";
        return;
    }
    const ZRCSDKError result = m_meetingService->SendMeetingPassword(m_pendingPasscode.toStdString());
    if (!sdkSucceeded(result)) {
        qWarning() << "[ZRCSDKAdapter] SendMeetingPassword failed with SDK error"
                   << static_cast<int>(result);
    }
#else
    Q_UNUSED(wrongAndRetry)
#endif
}

void ZRCSDKAdapter::handleUpdateAudioStatus(bool isMuted)
{
    m_audioMuted = isMuted;
    emit audioStatusChanged(isMuted);
}

void ZRCSDKAdapter::handleUpdateVideoStatus(bool isMuted)
{
    m_videoMuted = isMuted;
    emit videoStatusChanged(isMuted);
}

bool ZRCSDKAdapter::unpairRoom()
{
    qInfo() << "[ZRCSDKAdapter] Unpairing Zoom Room";
#ifdef USE_NATIVE_ZRC_LIB
    if (!m_roomService) {
        return false;
    }
    const ZRCSDKError result = m_roomService->UnpairRoom();
    return sdkSucceeded(result);
#else
    m_isPaired = false;
    m_pairedRoomName.clear();
    emit roomUnpaired("User unpair requested");
    return true;
#endif
}

bool ZRCSDKAdapter::startInstantMeeting()
{
    qInfo() << "[ZRCSDKAdapter] Starting Instant Meeting via ZRC SDK";
#ifdef USE_NATIVE_ZRC_LIB
    if (m_meetingService) {
        return (m_meetingService->StartInstantMeeting() == ZRCSDKERR_SUCCESS);
    }
    return false;
#else
    m_inMeeting = true;
    QString meetingId = QString::number(1000000000ULL + (QDateTime::currentMSecsSinceEpoch() % 8999999999ULL));
    QString topic = m_pairedRoomName.isEmpty() ? "ZoomRoom2 Meeting" : (m_pairedRoomName + " Instant Meeting");
    emit meetingStatusChanged("IN_MEETING", meetingId, topic);
    return true;
#endif
}

bool ZRCSDKAdapter::joinMeeting(const QString &meetingId, const QString &passcode)
{
    QString normalizedMeetingId = meetingId.trimmed();
    normalizedMeetingId.remove(' ');
    normalizedMeetingId.remove('-');
    if (normalizedMeetingId.isEmpty()) {
        return false;
    }

    qInfo() << "[ZRCSDKAdapter] Joining meeting" << normalizedMeetingId
            << "with passcode:" << !passcode.isEmpty();
    m_currentMeetingId = normalizedMeetingId;
    m_currentMeetingTopic = QString("Meeting (%1)").arg(normalizedMeetingId);
    m_pendingPasscode = passcode;
#ifdef USE_NATIVE_ZRC_LIB
    if (!m_meetingService) {
        return false;
    }
    return sdkSucceeded(m_meetingService->JoinMeetingWithMeetingNumber(normalizedMeetingId.toStdString()));
#else
    m_inMeeting = true;
    emit meetingStatusChanged("IN_MEETING", normalizedMeetingId, m_currentMeetingTopic);
    return true;
#endif
}

bool ZRCSDKAdapter::leaveMeeting()
{
    qInfo() << "[ZRCSDKAdapter] Leaving Meeting";
#ifdef USE_NATIVE_ZRC_LIB
    if (!m_meetingService) {
        return false;
    }
    return sdkSucceeded(m_meetingService->ExitMeeting(ExitMeetingCmdLeave));
#else
    m_inMeeting = false;
    m_pendingPasscode.clear();
    m_currentMeetingId.clear();
    m_currentMeetingTopic.clear();
    emit meetingStatusChanged("IDLE", "", "");
    return true;
#endif
}

bool ZRCSDKAdapter::endMeetingForAll()
{
    qInfo() << "[ZRCSDKAdapter] Ending meeting for all participants";
#ifdef USE_NATIVE_ZRC_LIB
    if (!m_meetingService) {
        return false;
    }
    return sdkSucceeded(m_meetingService->ExitMeeting(ExitMeetingCmdEnd));
#else
    return leaveMeeting();
#endif
}

bool ZRCSDKAdapter::setAudioMute(bool mute)
{
#ifdef USE_NATIVE_ZRC_LIB
    if (!m_meetingAudioHelper) {
        return false;
    }
    return sdkSucceeded(m_meetingAudioHelper->UpdateMyAudioStatus(mute));
#else
    m_audioMuted = mute;
    emit audioStatusChanged(m_audioMuted);
    return true;
#endif
}

bool ZRCSDKAdapter::setVideoMute(bool mute)
{
#ifdef USE_NATIVE_ZRC_LIB
    if (!m_meetingVideoHelper) {
        return false;
    }
    return sdkSucceeded(m_meetingVideoHelper->UpdateMyVideo(mute));
#else
    m_videoMuted = mute;
    emit videoStatusChanged(m_videoMuted);
    return true;
#endif
}
