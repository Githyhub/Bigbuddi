#pragma once

#include <QObject>
#include <QByteArray>
#include <QElapsedTimer>
#include <QHash>
#include <QImage>
#include <QString>
#include <QTimer>
#include <QVariantList>

class QNetworkAccessManager;
class QNetworkReply;
class QTcpServer;

#ifdef USE_NATIVE_MEETING_SDK
#include "auth_service_interface.h"
#include "meeting_service_interface.h"
#include "meeting_service_components/meeting_audio_interface.h"
#include "meeting_service_components/meeting_participants_ctrl_interface.h"
#include "meeting_service_components/meeting_recording_interface.h"
#include "meeting_service_components/meeting_sharing_interface.h"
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
    , public ZOOMSDK::IMeetingRecordingCtrlEvent
    , public ZOOMSDK::IMeetingShareCtrlEvent
#endif
{
    Q_OBJECT

public:
    explicit MeetingSDKAdapter(QObject *parent = nullptr);
    ~MeetingSDKAdapter() override;

    bool initialize();
    void shutdown();
    bool authenticate(const QString &jwt);
    bool saveCredentials(const QString &clientId, const QString &clientSecret);
    bool clearCredentials();
    bool hasStoredCredentials() const;
    bool saveOAuthCredentials(const QString &publicClientId);
    bool clearOAuthCredentials();
    bool startOAuthAuthorization();
    void cancelOAuthAuthorization(const QString &reason);
    bool hasStoredOAuthCredentials() const;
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
    bool performMeetingTool(const QString &action);
    bool sendChatMessage(const QString &text);

signals:
    void sdkInitialized(bool success);
    void connectionStateChanged(int state);
    void pairResult(bool success, const QString &roomName, const QString &message);
    void roomUnpaired(const QString &reason);
    void meetingStatusChanged(const QString &status, const QString &meetingId, const QString &topic);
    void audioStatusChanged(bool isMuted);
    void videoStatusChanged(bool isMuted);
    void credentialsStateChanged(bool stored, const QString &message);
    void oauthStateChanged(bool configured,
                           bool authorized,
                           const QString &message,
                           const QString &verificationUrl,
                           const QString &userCode);
    void participantsChanged(const QVariantList &participants);
    void videoFrameReady(quint32 userId, const QImage &frame);
    void videoFrameRemoved(quint32 userId);
    void participantVideoStatusChanged(const QString &message);
    void meetingToolsChanged(bool sharing, bool locked, bool waitingRoom);
    void chatMessagesChanged(const QVariantList &messages);
    void meetingToolError(const QString &message);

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

    void onRecordingStatus(ZOOMSDK::RecordingStatus status) override;
    void onCloudRecordingStatus(ZOOMSDK::RecordingStatus) override {}
    void onRecordPrivilegeChanged(bool canRecord) override;
    void onLocalRecordingPrivilegeRequestStatus(ZOOMSDK::RequestLocalRecordingStatus) override {}
    void onRequestCloudRecordingResponse(ZOOMSDK::RequestStartCloudRecordingStatus) override {}
    void onLocalRecordingPrivilegeRequested(ZOOMSDK::IRequestLocalRecordingPrivilegeHandler *) override {}
    void onStartCloudRecordingRequested(ZOOMSDK::IRequestStartCloudRecordingHandler *) override {}
    void onCloudRecordingStorageFull(time_t) override {}
    void onEnableAndStartSmartRecordingRequested(ZOOMSDK::IRequestEnableAndStartSmartRecordingHandler *) override {}
    void onSmartRecordingEnableActionCallback(ZOOMSDK::ISmartRecordingEnableActionHandler *) override {}
    void onTranscodingStatusChanged(ZOOMSDK::TranscodingStatus, const zchar_t *) override {}
    void onSharingStatus(ZOOMSDK::ZoomSDKSharingSourceInfo) override;
    void onFailedToStartShare() override;
    void onShareContentNotification(ZOOMSDK::ZoomSDKSharingSourceInfo) override {}
    void onMultiShareSwitchToSingleShareNeedConfirm(ZOOMSDK::IShareSwitchMultiToSingleConfirmHandler *) override {}
    void onShareSettingTypeChangedNotification(ZOOMSDK::ShareSettingType) override {}
    void onSharedVideoEnded() override {}
    void onVideoFileSharePlayError(ZOOMSDK::ZoomSDKVideoFileSharePlayError) override {}
    void onOptimizingShareForVideoClipStatusChanged(ZOOMSDK::ZoomSDKSharingSourceInfo) override {}

    unsigned int selfUserId() const;
    static QString sdkErrorText(ZOOMSDK::SDKError error);
    void loadStoredCredentials();
    void loadStoredOAuthCredentials();
    void refreshMeetingTools();
    void beginOAuthPkceAuthorization();
    void handleOAuthCallbackConnection();
    void exchangeOAuthAuthorizationCode(const QString &code);
    void refreshOAuthAccessToken();
    void requestLocalRecordingJoinToken();
    void continuePendingJoinWithOAuth();
    void handleOAuthTokenReply(QNetworkReply *reply, bool refreshGrant);
    void saveOAuthRefreshToken(const QByteArray &refreshToken);
    void setOAuthState(const QString &message);
    void setOAuthState(const QString &message,
                       const QString &verificationUrl,
                       const QString &userCode);
    void clearTransientOAuthTokens();
    bool authenticateWithPublicClientId();
    QString generateMeetingJwt(const QString &meetingId) const;
    bool submitPendingJoin();
    void refreshParticipants();
    void updateVideoQuality();
    void applyCameraFrameRate();
    void syncVideoRenderers(const QList<unsigned int> &videoUserIds);
    bool ensureParticipantVideoStarted();
    void removeVideoRenderer(unsigned int userId);
    void clearVideoRenderers();
    void setParticipantVideoStatus(const QString &message);
    void clearMeetingData();
    void publishVideoFrame(unsigned int userId, quint64 generation, const QImage &frame);

    struct VideoRendererHandle {
        ZOOMSDK::IZoomSDKRenderer *renderer = nullptr;
        MeetingVideoRendererDelegate *delegate = nullptr;
        quint64 generation = 0;
    };

    friend class MeetingVideoRendererDelegate;

    ZOOMSDK::IAuthService *m_authService = nullptr;
    ZOOMSDK::IMeetingService *m_meetingService = nullptr;
    QHash<unsigned int, VideoRendererHandle> m_videoRenderers;
    quint64 m_videoRendererGeneration = 0;
    quint64 m_lastCpuBusy = 0;
    quint64 m_lastCpuTotal = 0;
    int m_videoQualityTier = 0;
    int m_videoQualityPressure = 0;
    int m_videoQualityRecovery = 0;
    bool m_cameraFrameRateApplied = false;
    QVariantList m_lastParticipants;
    QVariantList m_lastChatMessages;
    bool m_toolSharing = false;
    bool m_toolLocked = false;
    bool m_toolWaitingRoom = false;
    bool m_rawVideoStarted = false;
    QElapsedTimer m_rawVideoRetryTimer;
    QString m_participantVideoStatus;
    QNetworkAccessManager *m_networkManager = nullptr;
    QTcpServer *m_oauthCallbackServer = nullptr;
    QTimer m_oauthCallbackTimer;
    QByteArray m_oauthRefreshToken;
    QByteArray m_oauthAccessToken;
    QByteArray m_oauthCodeVerifier;
    QByteArray m_oauthStateToken;
    QByteArray m_pendingPublicAppKey;
    QByteArray m_pendingAppPrivilegeToken;
    QString m_oauthClientId;
    QString m_oauthVerificationUrl;
    QString m_oauthUserCode;
    QString m_oauthRedirectUri;
    QString m_oauthStatus = QStringLiteral("Checking Ubuntu Keyring…");
    qint64 m_oauthAccessTokenExpiresAt = 0;
    bool m_oauthAuthorized = false;
    bool m_oauthRequestPending = false;
    bool m_joinWaitingForOAuth = false;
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
    QByteArray m_pendingJwt;
    QElapsedTimer m_authTimer;
    QTimer m_authProgressTimer;
    QTimer m_participantRefreshTimer;
    quint64 m_authAttempt = 0;
    bool m_authSlowWarningLogged = false;
    bool m_joinAfterAuthentication = false;
    bool m_credentialsLoading = false;
};
