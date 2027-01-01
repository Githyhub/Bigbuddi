#pragma once

#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QNetworkInterface>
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
class RtmsVideoSource;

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
    Q_PROPERTY(QString participantVideoStatus READ participantVideoStatus NOTIFY participantVideoStatusChanged)
    Q_PROPERTY(int speakerVolume READ speakerVolume WRITE setSpeakerVolume NOTIFY speakerVolumeChanged)
    Q_PROPERTY(QString layoutMode READ layoutMode NOTIFY layoutModeChanged)
    Q_PROPERTY(QString zrcStatus READ zrcStatus NOTIFY zrcStatusChanged)
    Q_PROPERTY(QString zrcPairedRoomName READ zrcPairedRoomName NOTIFY zrcPairedRoomNameChanged)
    Q_PROPERTY(QString backendMode READ backendMode CONSTANT)
    Q_PROPERTY(bool rtmsVideoEnabled READ rtmsVideoEnabled CONSTANT)
    Q_PROPERTY(QObject* rtmsVideoSource READ rtmsVideoSource CONSTANT)
    Q_PROPERTY(bool pairingSupported READ pairingSupported CONSTANT)
    Q_PROPERTY(bool meetingSdkCredentialsStored READ meetingSdkCredentialsStored NOTIFY meetingSdkCredentialsChanged)
    Q_PROPERTY(QString meetingSdkCredentialStatus READ meetingSdkCredentialStatus NOTIFY meetingSdkCredentialsChanged)
    Q_PROPERTY(bool oauthCredentialsStored READ oauthCredentialsStored NOTIFY oauthStateChanged)
    Q_PROPERTY(bool oauthAuthorized READ oauthAuthorized NOTIFY oauthStateChanged)
    Q_PROPERTY(QString oauthStatus READ oauthStatus NOTIFY oauthStateChanged)
    Q_PROPERTY(QString oauthVerificationUrl READ oauthVerificationUrl NOTIFY oauthStateChanged)
    Q_PROPERTY(QString oauthUserCode READ oauthUserCode NOTIFY oauthStateChanged)
    Q_PROPERTY(bool kioskMode READ kioskMode WRITE setKioskMode NOTIFY kioskModeChanged)
    Q_PROPERTY(bool tvWindowVisible READ tvWindowVisible WRITE setTvWindowVisible NOTIFY tvWindowVisibleChanged)
    Q_PROPERTY(bool monitorWindowVisible READ monitorWindowVisible WRITE setMonitorWindowVisible NOTIFY monitorWindowVisibleChanged)
    Q_PROPERTY(int micLevel READ micLevel NOTIFY micLevelChanged)
    Q_PROPERTY(QString cameraPreset1 READ cameraPreset1 NOTIFY cameraPresetsChanged)
    Q_PROPERTY(QString cameraPreset2 READ cameraPreset2 NOTIFY cameraPresetsChanged)
    Q_PROPERTY(QString cameraPreset3 READ cameraPreset3 NOTIFY cameraPresetsChanged)
    Q_PROPERTY(QString backgroundImage READ backgroundImage WRITE setBackgroundImage NOTIFY backgroundImageChanged)
    Q_PROPERTY(QVariantList chatMessages READ chatMessages NOTIFY chatMessagesChanged)
    Q_PROPERTY(QString meetingToolError READ meetingToolError NOTIFY meetingToolErrorChanged)
    Q_PROPERTY(bool hostToolsAvailable READ hostToolsAvailable NOTIFY participantsChanged)

public:
    explicit RoomEngine(QObject *parent = nullptr);
    ~RoomEngine() override;

    bool initialize();
    bool rtmsVideoEnabled() const;
    QObject *rtmsVideoSource() const;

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
    QString participantVideoStatus() const { return m_participantVideoStatus; }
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
    QVariantList chatMessages() const { return m_chatMessages; }
    QString meetingToolError() const { return m_meetingToolError; }
    bool hostToolsAvailable() const;
    bool meetingSdkCredentialsStored() const { return m_meetingSdkCredentialsStored; }
    QString meetingSdkCredentialStatus() const { return m_meetingSdkCredentialStatus; }
    bool oauthCredentialsStored() const { return m_oauthCredentialsStored; }
    bool oauthAuthorized() const { return m_oauthAuthorized; }
    QString oauthStatus() const { return m_oauthStatus; }
    QString oauthVerificationUrl() const { return m_oauthVerificationUrl; }
    QString oauthUserCode() const { return m_oauthUserCode; }

    // Property Setters
    void setRoomName(const QString &name);
    void setSharingKey(const QString &key);
    void setSpeakerVolume(int volume);
    void setKioskMode(bool enabled);
    void setTvWindowVisible(bool visible);
    void setMonitorWindowVisible(bool visible);
    void setBackgroundImage(const QString &bg);
    void setVideoProvider(MeetingVideoProvider *provider);

    // QML Invokable Methods
    Q_INVOKABLE bool pairWithActivationCode(const QString &code);
    Q_INVOKABLE bool authenticateMeetingSdk(const QString &jwt);
    Q_INVOKABLE bool saveMeetingSdkCredentials(const QString &clientId, const QString &clientSecret);
    Q_INVOKABLE bool clearMeetingSdkCredentials();
    Q_INVOKABLE bool saveOAuthCredentials(const QString &publicClientId);
    Q_INVOKABLE bool clearOAuthCredentials();
    Q_INVOKABLE bool startOAuthAuthorization();
    void cancelOAuthAuthorization(const QString &reason);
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
    Q_INVOKABLE void sendReaction(const QString &emoji);
    Q_INVOKABLE void muteAllParticipants();
    Q_INVOKABLE bool sendChatMessage(const QString &text);
    Q_INVOKABLE void clearMeetingToolError() { m_meetingToolError.clear(); emit meetingToolErrorChanged(); }
    Q_INVOKABLE void minimizeWindow(const QString &target = "both");
    Q_INVOKABLE void recallCameraPreset(int index);
    Q_INVOKABLE void saveCameraPreset(int index, const QString &name);
    Q_INVOKABLE void testSpeakerTone();
    Q_INVOKABLE void triggerPTZ(const QString &command);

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
    void participantVideoStatusChanged();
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
    void chatMessagesChanged();
    void meetingToolErrorChanged();
    void meetingSdkCredentialsChanged();
    void oauthStateChanged();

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
#ifdef USE_MEETING_SDK_BACKEND
    void onMeetingSdkCredentialsStateChanged(bool stored, const QString &message);
    void onOAuthStateChanged(bool configured,
                             bool authorized,
                             const QString &message,
                             const QString &verificationUrl,
                             const QString &userCode);
    void onParticipantsChanged(const QVariantList &participants);
    void onVideoFrameReady(quint32 userId, const QImage &frame);
#endif

private:
    QString detectLocalIP() const;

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
    QString m_participantVideoStatus;
    QVariantList m_chatMessages;
    QString m_meetingToolError;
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
    bool m_meetingSdkCredentialsStored = false;
    QString m_meetingSdkCredentialStatus = QStringLiteral("Checking Ubuntu Keyring…");
    bool m_oauthCredentialsStored = false;
    bool m_oauthAuthorized = false;
    QString m_oauthStatus = QStringLiteral("Checking Ubuntu Keyring…");
    QString m_oauthVerificationUrl;
    QString m_oauthUserCode;

    QTimer *m_durationTimer = nullptr;
    QTimer *m_micTimer = nullptr;

    RoomBackendAdapter *m_zrcAdapter = nullptr;
    CSAPIServer *m_csapiServer = nullptr;
    MeetingVideoProvider *m_videoProvider = nullptr;
#ifdef USE_RTMS_SDK
    RtmsVideoSource *m_rtmsSource = nullptr;
#endif
};
