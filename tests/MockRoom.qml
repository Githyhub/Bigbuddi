import QtQuick
QtObject {
    property string roomName: "Studio"
    property string sharingKey: ""
    property string pairingPin: ""
    property string ipAddress: ""
    property bool inMeeting: false
    property string meetingId: ""
    property string meetingTopic: ""
    property int meetingDuration: 0
    property bool audioMuted: false
    property bool videoMuted: false
    property bool screenSharing: false
    property bool hostToolsAvailable: false
    property var chatMessages: []
    property string meetingToolError: ""
    property bool chatAccepted: false
    property int chatSendCalls: 0
    property string lastChatMessage: ""
    property bool meetingLocked: false
    property bool waitingRoomEnabled: false
    property bool recording: false
    property int participantCount: 0
    property var participants: []
    property string participantVideoStatus: ""
    property bool rtmsVideoEnabled: false
    property var rtmsVideoSource: null
    property int speakerVolume: 50
    property string layoutMode: "gallery"
    property string zrcStatus: "UNPAIRED"
    property string zrcPairedRoomName: ""
    property string backendMode: "MEETING"
    property bool pairingSupported: false
    property bool meetingSdkCredentialsStored: false
    property string meetingSdkCredentialStatus: "Credentials not stored"
    property bool oauthCredentialsStored: false
    property bool oauthAuthorized: false
    property string oauthStatus: "OAuth credentials not stored"
    property string oauthVerificationUrl: ""
    property string oauthUserCode: ""
    property bool kioskMode: false
    property bool tvWindowVisible: true
    property bool monitorWindowVisible: true
    property int micLevel: 0
    property string cameraPreset1: "Preset 1"
    property string cameraPreset2: "Preset 2"
    property string cameraPreset3: "Preset 3"
    property string backgroundImage: "qrc:/background.jpg"
    signal reactionReceived(string emoji)
    property bool joinAccepted: false
    property string joinedId: ""
    property string joinedPasscode: ""
    property int leaveCalls: 0
    property int endCalls: 0
    property int oauthSaveCalls: 0
    property int oauthAuthorizeCalls: 0
    property int oauthClearCalls: 0
    property int sdkCredentialSaveCalls: 0
    function joinMeeting(id, passcode) { joinedId = id; joinedPasscode = passcode; return joinAccepted }
    function pairWithActivationCode() { return true }
    function authenticateMeetingSdk() { return true }
    function saveMeetingSdkCredentials() { sdkCredentialSaveCalls++; return true }
    function clearMeetingSdkCredentials() { return true }
    function saveOAuthCredentials() { oauthSaveCalls++; return true }
    function clearOAuthCredentials() { oauthClearCalls++; return true }
    function startOAuthAuthorization() { oauthAuthorizeCalls++; return true }
    function unpairRoom() { return true }
    function startInstantMeeting() { return true }
    function leaveMeeting() { leaveCalls++; return true }
    function endMeetingForAll() { endCalls++; return true }
    function toggleAudio() { audioMuted = !audioMuted; return true }
    function toggleVideo() { videoMuted = !videoMuted; return true }
    function toggleScreenShare() { screenSharing = !screenSharing; return true }
    function setLayoutMode(value) { layoutMode = value; return true }
    function toggleMeetingLock() { meetingLocked = !meetingLocked; return true }
    function toggleWaitingRoom() { waitingRoomEnabled = !waitingRoomEnabled; return true }
    function clearMeetingToolError() { meetingToolError = "" }
    function sendChatMessage(value) { chatSendCalls++; lastChatMessage = value; return chatAccepted }
    function toggleRecording() { return true }
    function sendReaction(emoji) { reactionReceived(emoji) }
    function muteAllParticipants() { return true }
    function minimizeWindow() { return true }
    function recallCameraPreset() { return true }
    function saveCameraPreset() { return true }
    function testSpeakerTone() { return true }
    function triggerPTZ() { return true }
    function setRoomName(value) { roomName = value }
    function setKioskMode(value) { kioskMode = value }
    function setTvWindowVisible(value) { tvWindowVisible = value }
    function setSpeakerVolume(value) { speakerVolume = value }
}
