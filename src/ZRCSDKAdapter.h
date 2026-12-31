#pragma once

#include <QObject>
#include <QString>
#include <QTimer>
#include <memory>

#ifdef USE_NATIVE_ZRC_LIB
#include "IZRCSDK.h"
#include "IZoomRoomsService.h"
#include "IPreMeetingService.h"
#include "IMeetingService.h"
#include "IMeetingAudioHelper.h"
#include "IMeetingVideoHelper.h"
USING_NS_ZRCSDK
#endif

class ZRCSDKAdapter : public QObject
{
    Q_OBJECT

public:
    explicit ZRCSDKAdapter(QObject *parent = nullptr);
    ~ZRCSDKAdapter() override;

    bool initialize();
    void shutdown();

    // Core ZRC SDK Actions adhering to official workflow
    bool pairWithActivationCode(const QString &activationCode);
    bool unpairRoom();
    bool startInstantMeeting();
    bool joinMeeting(const QString &meetingId, const QString &passcode);
    bool leaveMeeting();
    bool endMeetingForAll();
    bool setAudioMute(bool mute);
    bool setVideoMute(bool mute);

    // Getters for device information provided to Zoom Admin portal
    QString deviceManufacturer() const { return m_deviceManufacturer; }
    QString deviceModel() const { return m_deviceModel; }
    QString deviceSerialNumber() const { return m_deviceSerial; }
    QString deviceMacAddress() const { return m_deviceMac; }

signals:
    void sdkInitialized(bool success);
    void connectionStateChanged(int state); // 0: Established, 1: Connected, 2: Disconnected
    void pairResult(bool success, const QString &roomName, const QString &message);
    void roomUnpaired(const QString &reason);
    void meetingStatusChanged(const QString &status, const QString &meetingId, const QString &topic);
    void audioStatusChanged(bool isMuted);
    void videoStatusChanged(bool isMuted);

private slots:
    void onHeartbeatTimer();

private:
    void handleZRConnectionStateChanged(int state);
    void handlePairRoomResult(int result);
    void handleUpdateMeetingStatus(int meetingStatus);
    void handleUpdateMeetingInfo(const QString &meetingId, const QString &topic);
    void handleMeetingPasswordRequest(bool wrongAndRetry);
    void handleUpdateAudioStatus(bool isMuted);
    void handleUpdateVideoStatus(bool isMuted);

    QTimer *m_heartbeatTimer = nullptr;
    bool m_initialized = false;
    bool m_isPaired = false;
    QString m_pairedRoomName;
    bool m_inMeeting = false;
    bool m_audioMuted = false;
    bool m_videoMuted = false;

    // Device Metadata (reported to Zoom Portal under Third-Party Controllers)
    QString m_deviceManufacturer = "ZoomLab";
    QString m_deviceModel = "Bigbuddi Controller";
    QString m_deviceSerial = "OPENROOM-UNSET";
    QString m_deviceMac = "00:00:00:00:00:00";
    QString m_appName = "Bigbuddi Native ZRC";
    QString m_appVersion = "1.0.0";
    QString m_deviceIp = "127.0.0.1";
    QString m_pendingPasscode;
    QString m_currentMeetingId;
    QString m_currentMeetingTopic;

#ifdef USE_NATIVE_ZRC_LIB
    IZRCSDK *m_sdk = nullptr;
    IZoomRoomsService *m_roomService = nullptr;
    IPreMeetingService *m_preMeetingService = nullptr;
    IMeetingService *m_meetingService = nullptr;
    IMeetingAudioHelper *m_meetingAudioHelper = nullptr;
    IMeetingVideoHelper *m_meetingVideoHelper = nullptr;

    class OpenRoomZRCSDKSink;
    class OpenRoomZoomRoomsServiceSink;
    class OpenRoomPreMeetingServiceSink;
    class OpenRoomMeetingServiceSink;
    class OpenRoomMeetingAudioHelperSink;
    class OpenRoomMeetingVideoHelperSink;

    std::unique_ptr<OpenRoomZRCSDKSink> m_sdkSink;
    std::unique_ptr<OpenRoomZoomRoomsServiceSink> m_roomSink;
    std::unique_ptr<OpenRoomPreMeetingServiceSink> m_preMeetingSink;
    std::unique_ptr<OpenRoomMeetingServiceSink> m_meetingSink;
    std::unique_ptr<OpenRoomMeetingAudioHelperSink> m_audioSink;
    std::unique_ptr<OpenRoomMeetingVideoHelperSink> m_videoSink;
#endif
};
