import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "components"

Control {
    id: root
    anchors.fill: parent
    background: Item {
        Image {
            objectName: "mainWallpaper"
            anchors.fill: parent
            source: room.backgroundImage
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
        }
        Rectangle {
            anchors.fill: parent
            color: Qt.rgba(BrandTheme.primary.r, BrandTheme.primary.g, BrandTheme.primary.b, 0.25)
        }
    }
    palette.window: BrandTheme.panelTint
    palette.windowText: BrandTheme.text
    palette.base: BrandTheme.fieldTint
    palette.text: BrandTheme.text
    palette.button: BrandTheme.fieldTint
    palette.buttonText: BrandTheme.text
    palette.highlight: BrandTheme.primary
    palette.highlightedText: BrandTheme.primaryText
    palette.light: BrandTheme.background
    palette.mid: BrandTheme.border
    palette.dark: BrandTheme.primary
    property string currentTab: "dial"
    readonly property bool showLobby: !room.inMeeting && currentTab === "dial" && width >= 1050

    Shortcut { sequence: "Ctrl+Shift+L"; context: Qt.ApplicationShortcut; onActivated: backendConsole.showWindow() }
    Connections {
        target: room
        function onInMeetingChanged() {
            roomMenu.close()
            meetingControlsDialog.close()
            endMeetingDialog.close()
            if (!room.inMeeting) root.currentTab = "dial"
        }
    }
    BrandDialog {
        id: endMeetingDialog
        objectName: "endMeetingDialog"
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(420, root.width - 32)
        height: Math.min(380, root.height - 32)
        title: "Leave this meeting?"
        modal: true
        standardButtons: Dialog.Cancel
        contentItem: ColumnLayout {
            spacing: 12
            Label {
                Layout.fillWidth: true
                text: "Leave the call, or end the meeting for everyone if you are the host."
                wrapMode: Text.WordWrap
            }
            BrandButton {
                objectName: "leaveMeetingButton"
                Layout.fillWidth: true
                implicitHeight: 48
                text: "Leave meeting"
                onClicked: { room.leaveMeeting(); endMeetingDialog.close() }
            }
            BrandButton {
                objectName: "endMeetingForAllButton"
                Layout.fillWidth: true
                implicitHeight: 48
                text: "End meeting for everyone"
                onClicked: { room.endMeetingForAll(); endMeetingDialog.close() }
            }
        }
    }
    BrandDialog {
        id: meetingControlsDialog
        objectName: "meetingControlsDialog"
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(900, root.width - 32)
        height: Math.min(800, root.height - 32)
        title: "Meeting controls"
        modal: true
        standardButtons: Dialog.Close
        onClosed: advancedControls.activeModal = ""
        contentItem: ScrollView {
            id: controlsScroll
            clip: true
            Item {
                width: Math.max(680, controlsScroll.availableWidth)
                height: Math.max(650, controlsScroll.availableHeight)
                MeetingControls { id: advancedControls; anchors.fill: parent }
            }
        }
    }
    BrandDialog {
        id: installDialog
        objectName: "deviceInstallDialog"
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(520, root.width - 32)
        height: Math.min(500, root.height - 32)
        modal: true
        title: "Install camera and microphone support?"
        standardButtons: Dialog.Yes | Dialog.No
        onAccepted: deviceDiagnostics.installSupport()
        contentItem: ScrollView {
            id: installScroll
            contentWidth: availableWidth
            clip: true
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
            ColumnLayout {
                width: installScroll.availableWidth
                spacing: 14
                Label { Layout.fillWidth: true; text: "Do you want to install the missing support packages? Yes opens a terminal and runs sudo apt-get update, then sudo apt-get install. Enter your Ubuntu password in that terminal (typing is hidden). OpenRoom does not collect or save it."; wrapMode: Text.WordWrap }
                Label { Layout.fillWidth: true; text: deviceDiagnostics.missingPackages.join("\n"); wrapMode: Text.WrapAnywhere; font.family: "Monospace"; font.pixelSize: 12 }
                Label { Layout.fillWidth: true; text: "Install Cheese for webcam testing, PulseAudio Volume Control for microphone selection, and local diagnostic utilities. The optional Qt preview module is not required. OpenRoom will not replace your kernel, Jetson BSP, or Meeting SDK. Choosing No changes nothing."; wrapMode: Text.WordWrap }
                Label { Layout.fillWidth: true; visible: !deviceDiagnostics.canInstall; text: "Installation is unavailable while a meeting/check is active, or without apt, sudo, and Xfce/GNOME Terminal. See Settings for details."; wrapMode: Text.WordWrap }
            }
        }
        onOpened: standardButton(Dialog.Yes).enabled = deviceDiagnostics.canInstall
    }
    Connections {
        target: deviceDiagnostics
        function onInstallSuggested() { installDialog.open() }
        function onSupportChanged() {
            if (installDialog.visible) installDialog.standardButton(Dialog.Yes).enabled = deviceDiagnostics.canInstall
        }
    }

    Item {
        anchors.fill: parent
        RowLayout {
            anchors.fill: parent
            spacing: 0
            layoutDirection: Qt.RightToLeft
            Item {
                objectName: "mainStage"
                Layout.fillWidth: true
                Layout.fillHeight: true
                visible: room.inMeeting || root.showLobby
                MainTV { anchors.fill: parent; wallpaperVisible: false; minimalChrome: true }
            }
            Item {
                Layout.fillWidth: !root.showLobby
                Layout.preferredWidth: root.showLobby ? 450 : -1
                Layout.fillHeight: true
                visible: !room.inMeeting && root.currentTab === "dial"
                DialPad { objectName: "mainKeypad"; anchors.fill: parent; anchors.bottomMargin: 76 }
            }
        }
        PairingView { anchors.fill: parent; anchors.bottomMargin: 76; visible: !room.inMeeting && root.currentTab === "pair" }
        SettingsView {
            anchors.fill: parent
            anchors.bottomMargin: 76
            visible: !room.inMeeting && root.currentTab === "settings"
            onVisibleChanged: { if (visible && !deviceDiagnostics.installing) deviceDiagnostics.refreshSupport() }
        }
    }
    Button {
        id: settingsGear
        objectName: "settingsGearButton"
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 20
        width: 56
        height: 56
        z: 10
        Accessible.name: "Room settings and meeting controls"
        ToolTip.visible: hovered
        ToolTip.text: "Settings, meeting controls and backend logs"
        onClicked: roomMenu.open()
        contentItem: Canvas {
            implicitWidth: 32
            implicitHeight: 32
            onPaint: {
                var ctx = getContext("2d")
                ctx.clearRect(0, 0, width, height)
                var cx = width / 2
                var cy = height / 2
                var radius = Math.min(width, height) * 0.42
                ctx.beginPath()
                for (var i = 0; i < 32; ++i) {
                    var angle = i * Math.PI / 16
                    var r = (i % 4 === 1 || i % 4 === 2) ? radius : radius * 0.78
                    var x = cx + Math.cos(angle) * r
                    var y = cy + Math.sin(angle) * r
                    if (i === 0) ctx.moveTo(x, y)
                    else ctx.lineTo(x, y)
                }
                ctx.closePath()
                ctx.moveTo(cx + radius * 0.38, cy)
                ctx.arc(cx, cy, radius * 0.38, 0, Math.PI * 2, true)
                ctx.fillStyle = BrandTheme.text.toString()
                ctx.fill()
            }
        }
        background: Rectangle {
            radius: 28
            color: settingsGear.hovered || settingsGear.down ? BrandTheme.hoverTint : BrandTheme.buttonTint
            border.color: BrandTheme.lineColor
        }
    }
    Shortcut { sequence: "Ctrl+,"; context: Qt.ApplicationShortcut; onActivated: roomMenu.open() }
    BrandDialog {
        id: roomMenu
        objectName: "roomSettingsMenu"
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(420, root.width - 32)
        // A fixed footprint avoids Popup/ScrollView sizing loops on Qt 6.2.
        height: Math.min(560, root.height - 32)
        title: "Room settings"
        modal: true
        standardButtons: Dialog.Close
        contentItem: ScrollView {
            id: roomMenuScroll
            contentWidth: availableWidth
            clip: true
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
            ColumnLayout {
                id: roomMenuBody
                width: roomMenuScroll.availableWidth
                spacing: 12
                Label {
                    Layout.fillWidth: true
                    text: room.roomName + " · " + room.backendMode + " · " + room.zrcStatus
                    wrapMode: Text.WordWrap
                }
                BrandButton {
                    objectName: "joinScreenButton"
                    Layout.fillWidth: true
                    visible: !room.inMeeting
                    text: "Join meeting"
                    onClicked: { root.currentTab = "dial"; roomMenu.close() }
                }
                BrandButton {
                    objectName: "sdkScreenButton"
                    Layout.fillWidth: true
                    visible: !room.inMeeting
                    text: room.pairingSupported ? "Room pairing" : "SDK status"
                    onClicked: { root.currentTab = "pair"; roomMenu.close() }
                }
                BrandButton {
                    objectName: "applianceSettingsButton"
                    Layout.fillWidth: true
                    visible: !room.inMeeting
                    text: "Appliance settings"
                    onClicked: { root.currentTab = "settings"; roomMenu.close() }
                }
                GridLayout {
                    Layout.fillWidth: true
                    visible: room.inMeeting
                    columns: 2
                    columnSpacing: 8
                    rowSpacing: 8
                    Repeater {
                        model: [
                            { name: "mainAudioButton", label: room.audioMuted ? "Unmute" : "Mute", action: "audio" },
                            { name: "mainVideoButton", label: room.videoMuted ? "Start video" : "Stop video", action: "video" },
                            { name: "mainShareButton", label: room.screenSharing ? "Stop share" : "Share", action: "share" },
                            { name: "moreControlsButton", label: "Meeting controls", action: "more" },
                            { name: "mainEndButton", label: "Leave / end meeting", action: "end" }
                        ]
                        BrandButton {
                            objectName: modelData.name
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            Layout.preferredWidth: 1
                            text: modelData.label
                            onClicked: {
                                if (modelData.action === "audio") room.toggleAudio()
                                else if (modelData.action === "video") room.toggleVideo()
                                else if (modelData.action === "share") room.toggleScreenShare()
                                else if (modelData.action === "more") { roomMenu.close(); meetingControlsDialog.open() }
                                else { roomMenu.close(); endMeetingDialog.open() }
                            }
                        }
                    }
                }
                BrandButton {
                    objectName: "audioSetupButton"
                    Layout.fillWidth: true
                    text: "Audio setup / Volume Control"
                    enabled: deviceDiagnostics.pavucontrolReady && !deviceDiagnostics.installing
                    onClicked: { deviceDiagnostics.openAudioSettings(); roomMenu.close() }
                }
                BrandButton {
                    objectName: "logsButton"
                    Layout.fillWidth: true
                    text: "Backend logs"
                    onClicked: { roomMenu.close(); backendConsole.showWindow() }
                }
                BrandButton {
                    Layout.fillWidth: true
                    text: "Minimize OpenRoom"
                    onClicked: { roomMenu.close(); room.minimizeWindow("main") }
                }
            }
        }
    }
}
