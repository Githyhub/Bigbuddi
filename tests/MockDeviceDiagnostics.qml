import QtQuick
QtObject {
    property var missingPackages: ["cheese", "pavucontrol", "alsa-utils"]
    property string supportStatus: "Missing support packages"
    property string driverStatus: "Camera and audio capture kernel devices detected."
    property bool checking: false
    property bool installing: false
    property bool canInstall: true
    property bool cameraSupportReady: false
    property bool micSupportReady: true
    property bool cheeseReady: true
    property bool pavucontrolReady: true
    property string toolStatus: ""
    property int cheeseLaunches: 0
    property int pavucontrolLaunches: 0
    property var microphones: [{ label: "Test microphone", id: "fixture", backend: "fixture" }]
    property bool micRunning: false
    property int micLevel: 0
    property real micDb: -60
    property bool micClipping: false
    property string micStatus: "Microphone off"
    property bool meetingActive: false
    property int installCalls: 0
    property int refreshCalls: 0
    signal installSuggested()
    signal supportChanged()
    function refreshSupport() { refreshCalls++ }
    function installSupport() { installCalls++ }
    function startMicTest(index) { micRunning = true; micLevel = 50; micDb = -30 }
    function stopMicTest() { micRunning = false; micLevel = 0; micDb = -60 }
    function openCameraTest() { cheeseLaunches++; return true }
    function openAudioSettings() { pavucontrolLaunches++; return true }
}
