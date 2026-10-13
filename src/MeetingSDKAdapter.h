#pragma once

#include <QObject>
#include <QByteArray>
#include <QElapsedTimer>
#include <QHash>
#include <QImage>
#include <QString>
#include <QTimer>
#include <QVariantList>

#ifdef USE_NATIVE_MEETING_SDK
#include "auth_service_interface.h"
#include "meeting_service_interface.h"
#include "meeting_service_components/meeting_audio_interface.h"
#include "meeting_service_components/meeting_participants_ctrl_interface.h"
#include "meeting_service_components/meeting_video_interface.h"
#include "rawdata/rawdata_renderer_interface.h"
#include "rawdata/zoom_rawdata_api.h"
#include "zoom_sdk_raw_data_def.h"
#include "zoom_sdk.h"

class MeetingVideoRendererDelegate;
#endif

class MeetingSDKAdapter : public QObject
#ifdef USE_NATIVE_MEETING_SDK
    , public ZOOMSDK::IAuthServiceEvent
    , public ZOOMSDK::IMeetingServiceEvent
#endif
{
    Q_OBJECT

public:
    explicit MeetingSDKAdapter(QObject *parent = nullptr);
    ~MeetingSDKAdapter() override;

    bool initialize();
    void shutdown();
    bool authenticate(const QString &jwt);
    bool authenticateWithStoredCredentials(const QString &meetingId = QString());
    void setDirectJwt(const QString &jwt);
    QString directJwt() const { return m_directJwt; }
    QString clientId() const { return m_clientId; }
    bool isAuthenticated() const { return m_authenticated; }
    static bool isJwtValidAndNotExpired(const QString &jwt);
    bool saveCredentials(const QString &clientId, const QString &clientSecret);
    bool clearCredentials();
    bool hasStoredCredentials() const;

    // Kept API-compatible with ZRCSDKAdapter so RoomEngine can select either
    // supported Zoom integration at configure time.
    bool pairWithActivationCode(const QString &activationCode);
    bool unpairRoom();
    bool startInstantMeeting();
    bool joinMeeting(const QString &meetingId, const QString &passcode);
    bool leaveMeeting();
    bool endMeetingForAll();
    bool setAudioMute(bool mute);
    bool setVideoMute(bool mute);

signals:
    void sdkInitialized(bool success);
    void connectionStateChanged(int state);
    void pairResult(bool success, const QString &roomName, const QString &message);
    void roomUnpaired(const QString &reason);
    void meetingStatusChanged(const QString &status, const QString &meetingId, const QString &topic);
    void audioStatusChanged(bool isMuted);
    void videoStatusChanged(bool isMuted);
    void credentialsStateChanged(bool stored, const QString &message);
    void participantsChanged(const QVariantList &participants);
    void videoFrameReady(quint32 userId, const QImage &frame);

#ifdef USE_NATIVE_MEETING_SDK
private:
    void onAuthenticationReturn(ZOOMSDK::AuthResult result) override;
    void onLoginReturnWithReason(ZOOMSDK::LOGINSTATUS status,
                                 ZOOMSDK::IAccountInfo *accountInfo,
                                 ZOOMSDK::LoginFailReason reason) override;
    void onLogout() override;
    void onZoomIdentityExpired() override;
    void onZoomAuthIdentityExpired() override;

    void onMeetingStatusChanged(ZOOMSDK::MeetingStatus status, int result) override;
    void onMeetingStatisticsWarningNotification(ZOOMSDK::StatisticsWarningType type) override;
    void onMeetingParameterNotification(const ZOOMSDK::MeetingParameter *parameter) override;
    void onSuspendParticipantsActivities() override;
    void onAICompanionActiveChangeNotice(bool active) override;
    void onMeetingTopicChanged(const zchar_t *topic) override;
    void onMeetingFullToWatchLiveStream(const zchar_t *url) override;
    void onUserNetworkStatusChanged(ZOOMSDK::MeetingComponentType type,
                                    ZOOMSDK::ConnectionQuality level,
                                    unsigned int userId,
                                    bool uplink) override;

    void handleAuthenticationReturn(ZOOMSDK::AuthResult result);
    void handleMeetingStatusChanged(ZOOMSDK::MeetingStatus status, int result);
    unsigned int selfUserId() const;
    static QString sdkErrorText(ZOOMSDK::SDKError error);
    static QString meetingStatusText(ZOOMSDK::MeetingStatus status);
    void loadStoredCredentials();
    QString generateMeetingJwt(const QString &meetingId = QString()) const;
    bool submitPendingJoin();
    void refreshParticipants();
    void syncVideoRenderers(const QList<unsigned int> &videoUserIds);
    void clearMeetingData();
    void publishVideoFrame(unsigned int userId, const QImage &frame);

    struct VideoRendererHandle {
        ZOOMSDK::IZoomSDKRenderer *renderer = nullptr;
        MeetingVideoRendererDelegate *delegate = nullptr;
    };

    friend class MeetingVideoRendererDelegate;

    ZOOMSDK::IAuthService *m_authService = nullptr;
    ZOOMSDK::IMeetingService *m_meetingService = nullptr;
    QHash<unsigned int, VideoRendererHandle> m_videoRenderers;
    QVariantList m_lastParticipants;
    bool m_rawDataUnavailableLogged = false;
#endif

private:
    bool m_initialized = false;
    bool m_authenticated = false;
    bool m_inMeeting = false;
    bool m_audioMuted = false;
    bool m_videoMuted = false;
    QString m_pendingMeetingId;
    QString m_pendingPasscode;
    QString m_meetingTopic;
    QString m_clientId;
    QByteArray m_clientSecret;
    QString m_directJwt;
    QByteArray m_pendingJwt;
    QElapsedTimer m_authTimer;
    QTimer m_authProgressTimer;
    QTimer m_participantRefreshTimer;
    quint64 m_authAttempt = 0;
    bool m_authSlowWarningLogged = false;
    bool m_authPending = false;
    bool m_joinAfterAuthentication = false;
    bool m_credentialsLoading = false;
};
