#pragma once

#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QNetworkInterface>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrlQuery>
#ifdef USE_MEETING_SDK_BACKEND
#include "MeetingSDKAdapter.h"
using RoomBackendAdapter = MeetingSDKAdapter;
#else
#include "ZRCSDKAdapter.h"
using RoomBackendAdapter = ZRCSDKAdapter;
#endif

class CSAPIServer;
class MeetingVideoProvider;
class QImage;

class RoomEngine : public QObject
{
    Q_OBJECT

    // QML Properties
    Q_PROPERTY(QString roomName READ roomName WRITE setRoomName NOTIFY roomNameChanged)
    Q_PROPERTY(QString sharingKey READ sharingKey WRITE setSharingKey NOTIFY sharingKeyChanged)
    Q_PROPERTY(QString pairingPin READ pairingPin NOTIFY pairingPinChanged)
    Q_PROPERTY(QString ipAddress READ ipAddress NOTIFY ipAddressChanged)
    Q_PROPERTY(bool inMeeting READ inMeeting NOTIFY inMeetingChanged)
    Q_PROPERTY(QString meetingId READ meetingId NOTIFY meetingIdChanged)
    Q_PROPERTY(QString meetingTopic READ meetingTopic NOTIFY meetingTopicChanged)
    Q_PROPERTY(int meetingDuration READ meetingDuration NOTIFY meetingDurationChanged)
    Q_PROPERTY(bool audioMuted READ audioMuted NOTIFY audioMutedChanged)
    Q_PROPERTY(bool videoMuted READ videoMuted NOTIFY videoMutedChanged)
    Q_PROPERTY(bool screenSharing READ screenSharing NOTIFY screenSharingChanged)
    Q_PROPERTY(bool meetingLocked READ meetingLocked NOTIFY meetingLockedChanged)
    Q_PROPERTY(bool waitingRoomEnabled READ waitingRoomEnabled NOTIFY waitingRoomEnabledChanged)
    Q_PROPERTY(bool recording READ recording NOTIFY recordingChanged)
    Q_PROPERTY(int participantCount READ participantCount NOTIFY participantCountChanged)
    Q_PROPERTY(QVariantList participants READ participants NOTIFY participantsChanged)
    Q_PROPERTY(int speakerVolume READ speakerVolume WRITE setSpeakerVolume NOTIFY speakerVolumeChanged)
    Q_PROPERTY(QString layoutMode READ layoutMode NOTIFY layoutModeChanged)
    Q_PROPERTY(QString zrcStatus READ zrcStatus NOTIFY zrcStatusChanged)
    Q_PROPERTY(QString zrcPairedRoomName READ zrcPairedRoomName NOTIFY zrcPairedRoomNameChanged)
    Q_PROPERTY(QString backendMode READ backendMode CONSTANT)
    Q_PROPERTY(bool pairingSupported READ pairingSupported CONSTANT)
    Q_PROPERTY(bool meetingSdkCredentialsStored READ meetingSdkCredentialsStored NOTIFY meetingSdkCredentialsChanged)
    Q_PROPERTY(QString meetingSdkCredentialStatus READ meetingSdkCredentialStatus NOTIFY meetingSdkCredentialsChanged)
    Q_PROPERTY(QString meetingSdkClientId READ meetingSdkClientId NOTIFY meetingSdkCredentialsChanged)
    Q_PROPERTY(bool kioskMode READ kioskMode WRITE setKioskMode NOTIFY kioskModeChanged)
    Q_PROPERTY(bool tvWindowVisible READ tvWindowVisible WRITE setTvWindowVisible NOTIFY tvWindowVisibleChanged)
    Q_PROPERTY(bool monitorWindowVisible READ monitorWindowVisible WRITE setMonitorWindowVisible NOTIFY monitorWindowVisibleChanged)
    Q_PROPERTY(int micLevel READ micLevel NOTIFY micLevelChanged)
    Q_PROPERTY(QString cameraPreset1 READ cameraPreset1 NOTIFY cameraPresetsChanged)
    Q_PROPERTY(QString cameraPreset2 READ cameraPreset2 NOTIFY cameraPresetsChanged)
    Q_PROPERTY(QString cameraPreset3 READ cameraPreset3 NOTIFY cameraPresetsChanged)
    Q_PROPERTY(QString backgroundImage READ backgroundImage WRITE setBackgroundImage NOTIFY backgroundImageChanged)
    Q_PROPERTY(bool whiteboardActive READ whiteboardActive NOTIFY whiteboardActiveChanged)
    Q_PROPERTY(QString jwtToken READ jwtToken WRITE setJwtToken NOTIFY jwtTokenChanged)
    Q_PROPERTY(bool hasJwtToken READ hasJwtToken NOTIFY jwtTokenChanged)
    Q_PROPERTY(QString jwtStatus READ jwtStatus NOTIFY jwtStatusChanged)
    Q_PROPERTY(QString deviceOAuthUserCode READ deviceOAuthUserCode NOTIFY deviceOAuthChanged)
    Q_PROPERTY(QString deviceOAuthVerificationUri READ deviceOAuthVerificationUri NOTIFY deviceOAuthChanged)
    Q_PROPERTY(QString deviceOAuthStatus READ deviceOAuthStatus NOTIFY deviceOAuthChanged)
    Q_PROPERTY(int deviceOAuthExpiresIn READ deviceOAuthExpiresIn NOTIFY deviceOAuthChanged)
    Q_PROPERTY(bool deviceOAuthActive READ deviceOAuthActive NOTIFY deviceOAuthChanged)
    Q_PROPERTY(QVariantList logEntries READ logEntries NOTIFY logEntriesChanged)
    Q_PROPERTY(bool hasBackendError READ hasBackendError NOTIFY hasBackendErrorChanged)
    Q_PROPERTY(QString lastErrorMessage READ lastErrorMessage NOTIFY lastErrorMessageChanged)
    Q_PROPERTY(int errorCount READ errorCount NOTIFY errorCountChanged)
    Q_PROPERTY(bool debugTerminalVisible READ debugTerminalVisible WRITE setDebugTerminalVisible NOTIFY debugTerminalVisibleChanged)

public:
    static RoomEngine* instance() { return s_instance; }
    explicit RoomEngine(QObject *parent = nullptr);
    ~RoomEngine() override;

    bool initialize();

    // Property Getters
    QString roomName() const { return m_roomName; }
    QString sharingKey() const { return m_sharingKey; }
    QString pairingPin() const { return m_pairingPin; }
    QString ipAddress() const { return m_ipAddress; }
    bool inMeeting() const { return m_inMeeting; }
    QString meetingId() const { return m_meetingId; }
    QString meetingTopic() const { return m_meetingTopic; }
    int meetingDuration() const { return m_meetingDuration; }
    bool audioMuted() const { return m_audioMuted; }
    bool videoMuted() const { return m_videoMuted; }
    bool screenSharing() const { return m_screenSharing; }
    bool meetingLocked() const { return m_meetingLocked; }
    bool waitingRoomEnabled() const { return m_waitingRoomEnabled; }
    bool recording() const { return m_recording; }
    int participantCount() const { return m_participantCount; }
    QVariantList participants() const { return m_participants; }
    int speakerVolume() const { return m_speakerVolume; }
    QString layoutMode() const { return m_layoutMode; }
    QString zrcStatus() const { return m_zrcStatus; }
    QString zrcPairedRoomName() const { return m_zrcPairedRoomName; }
#ifdef USE_MEETING_SDK_BACKEND
    QString backendMode() const { return QStringLiteral("MEETING"); }
    bool pairingSupported() const { return false; }
#else
    QString backendMode() const { return QStringLiteral("ZRC"); }
    bool pairingSupported() const { return true; }
#endif
    bool kioskMode() const { return m_kioskMode; }
    bool tvWindowVisible() const { return m_tvWindowVisible; }
    bool monitorWindowVisible() const { return m_monitorWindowVisible; }
    int micLevel() const { return m_micLevel; }
    QString cameraPreset1() const { return m_cameraPreset1; }
    QString cameraPreset2() const { return m_cameraPreset2; }
    QString cameraPreset3() const { return m_cameraPreset3; }
    QString backgroundImage() const { return m_backgroundImage; }
    bool whiteboardActive() const { return m_whiteboardActive; }
    bool meetingSdkCredentialsStored() const { return m_meetingSdkCredentialsStored; }
    QString meetingSdkCredentialStatus() const { return m_meetingSdkCredentialStatus; }
    QString meetingSdkClientId() const;
    QString jwtToken() const { return m_jwtToken; }
    bool hasJwtToken() const { return !m_jwtToken.isEmpty(); }
    QString jwtStatus() const { return m_jwtStatus; }
    QString deviceOAuthUserCode() const { return m_deviceOAuthUserCode; }
    QString deviceOAuthVerificationUri() const { return m_deviceOAuthVerificationUri; }
    QString deviceOAuthStatus() const { return m_deviceOAuthStatus; }
    int deviceOAuthExpiresIn() const { return m_deviceOAuthExpiresIn; }
    bool deviceOAuthActive() const { return m_deviceOAuthActive; }
    QVariantList logEntries() const { return m_logEntries; }
    bool hasBackendError() const { return m_hasBackendError; }
    QString lastErrorMessage() const { return m_lastErrorMessage; }
    int errorCount() const { return m_errorCount; }
    bool debugTerminalVisible() const { return m_debugTerminalVisible; }

    // Property Setters
    void setRoomName(const QString &name);
    void setSharingKey(const QString &key);
    void setSpeakerVolume(int volume);
    void setKioskMode(bool enabled);
    void setTvWindowVisible(bool visible);
    void setMonitorWindowVisible(bool visible);
    void setBackgroundImage(const QString &bg);
    void setVideoProvider(MeetingVideoProvider *provider);
    void setDebugTerminalVisible(bool visible);
    void setJwtToken(const QString &jwt);

    // QML Invokable Methods
    Q_INVOKABLE bool pairWithActivationCode(const QString &code);
    Q_INVOKABLE bool authenticateMeetingSdk(const QString &jwt);
    Q_INVOKABLE bool authenticateWithJwt(const QString &jwt);
    Q_INVOKABLE bool authenticateWithCredentials(const QString &clientId = QString(), const QString &clientSecret = QString());
    Q_INVOKABLE void clearJwtToken();
    Q_INVOKABLE void startDeviceOAuth(const QString &clientId = QString());
    Q_INVOKABLE void cancelDeviceOAuth();
    Q_INVOKABLE void simulateDeviceOAuthApprove();
    Q_INVOKABLE bool saveMeetingSdkCredentials(const QString &clientId, const QString &clientSecret);
    Q_INVOKABLE bool clearMeetingSdkCredentials();
    Q_INVOKABLE bool unpairRoom();
    Q_INVOKABLE bool startInstantMeeting();
    Q_INVOKABLE bool joinMeeting(const QString &meetingId, const QString &passcode = "");
    Q_INVOKABLE bool leaveMeeting();
    Q_INVOKABLE bool endMeetingForAll();
    Q_INVOKABLE bool toggleAudio();
    Q_INVOKABLE bool toggleVideo();
    Q_INVOKABLE void toggleScreenShare();
    Q_INVOKABLE void setLayoutMode(const QString &mode);
    Q_INVOKABLE void toggleMeetingLock();
    Q_INVOKABLE void toggleWaitingRoom();
    Q_INVOKABLE void toggleRecording();
    Q_INVOKABLE void toggleWhiteboard();
    Q_INVOKABLE void sendReaction(const QString &emoji);
    Q_INVOKABLE void muteAllParticipants();
    Q_INVOKABLE void minimizeWindow(const QString &target = "both");
    Q_INVOKABLE void recallCameraPreset(int index);
    Q_INVOKABLE void saveCameraPreset(int index, const QString &name);
    Q_INVOKABLE void testSpeakerTone();
    Q_INVOKABLE void triggerPTZ(const QString &command);
    Q_INVOKABLE void toggleDebugTerminal();
    Q_INVOKABLE void clearLogs();
    Q_INVOKABLE void addLog(const QString &level, const QString &message);
    Q_INVOKABLE void dismissError();
    Q_INVOKABLE void triggerTestError(const QString &message = QString());

public slots:
    void appendLog(const QString &level, const QString &message);

signals:
    void roomNameChanged();
    void sharingKeyChanged();
    void pairingPinChanged();
    void ipAddressChanged();
    void inMeetingChanged();
    void meetingIdChanged();
    void meetingTopicChanged();
    void meetingDurationChanged();
    void audioMutedChanged();
    void videoMutedChanged();
    void screenSharingChanged();
    void meetingLockedChanged();
    void waitingRoomEnabledChanged();
    void recordingChanged();
    void participantCountChanged();
    void participantsChanged();
    void speakerVolumeChanged();
    void layoutModeChanged();
    void zrcStatusChanged();
    void zrcPairedRoomNameChanged();
    void kioskModeChanged();
    void tvWindowVisibleChanged();
    void monitorWindowVisibleChanged();
    void micLevelChanged();
    void cameraPresetsChanged();
    void backgroundImageChanged();
    void whiteboardActiveChanged();
    void meetingSdkCredentialsChanged();
    void jwtTokenChanged();
    void jwtStatusChanged();
    void deviceOAuthChanged();
    void logEntriesChanged();
    void hasBackendErrorChanged();
    void lastErrorMessageChanged();
    void errorCountChanged();
    void debugTerminalVisibleChanged();
    void backendErrorOccurred(const QString &level, const QString &message);

    // App Level Signals
    void reactionReceived(const QString &emoji);
    void requestWindowMinimize(const QString &target);
    void requestWindowVisibility(const QString &target, bool visible);
    void requestKioskMode(bool enabled);
    void playToneRequested(qreal frequency, int durationMs);

private slots:
    void onDurationTimer();
    void onMicSimTimer();
    void onPairResult(bool success, const QString &roomName, const QString &message);
    void onRoomUnpaired(const QString &reason);
    void onMeetingStatusChanged(const QString &status, const QString &meetingId, const QString &topic);
    void onAudioStatusChanged(bool isMuted);
    void onVideoStatusChanged(bool isMuted);
    void onDeviceCodeReply(QNetworkReply *reply);
    void onDevicePollTimer();
    void onDevicePollReply(QNetworkReply *reply);
    void onDeviceCountdown();
#ifdef USE_MEETING_SDK_BACKEND
    void onMeetingSdkCredentialsStateChanged(bool stored, const QString &message);
    void onParticipantsChanged(const QVariantList &participants);
    void onVideoFrameReady(quint32 userId, const QImage &frame);
#endif

private:
    QString detectLocalIP() const;

    static RoomEngine *s_instance;
    QVariantList m_logEntries;
    bool m_hasBackendError = false;
    QString m_lastErrorMessage;
    int m_errorCount = 0;
    bool m_debugTerminalVisible = false;

    QString m_roomName = "ZoomRoom2";
    QString m_sharingKey = "RPUEOO";
    QString m_pairingPin = "4892";
    QString m_ipAddress;
    bool m_inMeeting = false;
    QString m_meetingId;
    QString m_meetingTopic;
    int m_meetingDuration = 0;
    bool m_audioMuted = false;
    bool m_videoMuted = false;
    bool m_screenSharing = false;
    bool m_meetingLocked = false;
    bool m_waitingRoomEnabled = false;
    bool m_recording = false;
    int m_participantCount = 0;
    QVariantList m_participants;
    int m_speakerVolume = 65;
    QString m_layoutMode = "gallery";
    QString m_zrcStatus = "UNPAIRED";
    QString m_zrcPairedRoomName;
    bool m_kioskMode = false;
    bool m_tvWindowVisible = true;
    bool m_monitorWindowVisible = true;
    int m_micLevel = 25;
    QString m_cameraPreset1 = "Wide Room View";
    QString m_cameraPreset2 = "Presenter Podium";
    QString m_cameraPreset3 = "Conference Table";
    QString m_backgroundImage = "qrc:/background.jpg";
    bool m_whiteboardActive = false;
    bool m_meetingSdkCredentialsStored = false;
    QString m_meetingSdkCredentialStatus = QStringLiteral("Checking Ubuntu Keyring…");
    QString m_jwtToken;
    QString m_jwtStatus;

    // Device OAuth (RFC 8628)
    QNetworkAccessManager *m_netManager = nullptr;
    QString m_deviceOAuthUserCode;
    QString m_deviceOAuthDeviceCode;
    QString m_deviceOAuthVerificationUri;
    QString m_deviceOAuthStatus = QStringLiteral("IDLE");
    int m_deviceOAuthExpiresIn = 0;
    int m_deviceOAuthInterval = 5;
    bool m_deviceOAuthActive = false;
    QString m_deviceOAuthClientId;
    QTimer *m_deviceOAuthPollTimer = nullptr;
    QTimer *m_deviceOAuthCountdownTimer = nullptr;

    QTimer *m_durationTimer = nullptr;
    QTimer *m_micTimer = nullptr;

    RoomBackendAdapter *m_zrcAdapter = nullptr;
    CSAPIServer *m_csapiServer = nullptr;
    MeetingVideoProvider *m_videoProvider = nullptr;
};
