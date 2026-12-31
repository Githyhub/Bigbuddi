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
    property string currentTab: "home"
    readonly property bool showLobby: !room.inMeeting && currentTab === "home"
    Shortcut { sequence: "Escape"; enabled: root.currentTab !== "home"; onActivated: root.currentTab = "home" }

    Shortcut { sequence: "Ctrl+Shift+L"; context: Qt.ApplicationShortcut; onActivated: backendConsole.showWindow() }
    Connections {
        target: room
        function onInMeetingChanged() {
            roomMenu.close()
            meetingControlsDialog.close()
            endMeetingDialog.close()
            root.currentTab = "home"
        }
    }
    component LeaveChoice: Button {
        id: choice
        property string detail
        property bool endsForEveryone: false
        Layout.fillWidth: true
        padding: 12
        implicitHeight: optionBody.implicitHeight + topPadding + bottomPadding
        Accessible.name: text
        Accessible.description: detail
        background: Rectangle {
            radius: 11
            color: choice.endsForEveryone ? (choice.hovered || choice.down ? "#ffe4eb" : "#fff1f4")
                                         : choice.hovered || choice.down ? "#e6efff" : "white"
            border.color: choice.visualFocus ? "#245de0" : choice.endsForEveryone ? "#f4ccd6" : "#d9e4f3"
        }
        contentItem: ColumnLayout {
            id: optionBody
            spacing: 4
            Text {
                Layout.fillWidth: true
                text: choice.text
                color: choice.endsForEveryone ? "#941f39" : "#12223e"
                font.pixelSize: 15
                font.weight: Font.DemiBold
                wrapMode: Text.WordWrap
            }
            Text {
                Layout.fillWidth: true
                text: choice.detail
                color: choice.endsForEveryone ? "#763346" : "#52627a"
                font.pixelSize: 13
                wrapMode: Text.WordWrap
            }
        }
    }

    Dialog {
        id: endMeetingDialog
        objectName: "endMeetingDialog"
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(416, root.width - 32)
        height: Math.min(root.width < 370 ? 300 : 280, root.height - 32)
        padding: 18
        title: "Leave meeting?"
        modal: true
        closePolicy: Popup.CloseOnEscape
        header: null
        background: Rectangle {
            radius: 20
            color: "#f3f7fe"
            border.color: "#a9bcd8"
        }
        contentItem: ScrollView {
            id: leaveScroll
            contentWidth: availableWidth
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
            clip: true

            ColumnLayout {
                id: leaveActions
                width: leaveScroll.availableWidth
                spacing: 10
                RowLayout {
                    Layout.fillWidth: true
                    Layout.bottomMargin: 6
                    spacing: 12
                    Rectangle {
                        Layout.preferredWidth: 45
                        Layout.preferredHeight: 45
                        radius: 12
                        color: "#ab2b44"
                        RoomIcon { anchors.centerIn: parent; width: 27; height: 27; kind: "end" }
                    }
                    Label {
                        Layout.fillWidth: true
                        text: endMeetingDialog.title
                        color: "#12223e"
                        font.pixelSize: 23
                        font.weight: Font.DemiBold
                        wrapMode: Text.WordWrap
                    }
                }
                LeaveChoice {
                    objectName: "leaveMeetingButton"
                    text: "Leave meeting"
                    detail: "Exit the call on this device."
                    onClicked: { room.leaveMeeting(); endMeetingDialog.close() }
                }
                LeaveChoice {
                    objectName: "endMeetingForAllButton"
                    endsForEveryone: true
                    text: "End for everyone"
                    detail: "Hosts can disconnect all participants."
                    onClicked: { room.endMeetingForAll(); endMeetingDialog.close() }
                }
                Button {
                    id: stayButton
                    objectName: "stayInMeetingButton"
                    Layout.alignment: Qt.AlignRight
                    implicitWidth: 136
                    implicitHeight: 38
                    text: "Stay in meeting"
                    onClicked: endMeetingDialog.reject()
                    contentItem: Text {
                        text: stayButton.text
                        color: "#204a9f"
                        font.weight: Font.DemiBold
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        radius: 8
                        color: stayButton.hovered || stayButton.down ? "#dce9ff" : "#eaf1fc"
                        border.color: stayButton.visualFocus ? "#245de0" : "#dbe7fa"
                    }
                }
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
                MeetingControls {
                    id: advancedControls
                    anchors.fill: parent
                    onEndRequested: {
                        meetingControlsDialog.close()
                        endMeetingDialog.open()
                    }
                    onShareRequested: {
                        meetingControlsDialog.close()
                        meetingToolbar.requestScreenShare()
                    }
                }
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
                Label { Layout.fillWidth: true; text: "Do you want to install the missing support packages? Yes opens a terminal and runs sudo apt-get update, then sudo apt-get install. Enter your Ubuntu password in that terminal (typing is hidden). Bigbuddi does not collect or save it."; wrapMode: Text.WordWrap }
                Label { Layout.fillWidth: true; text: deviceDiagnostics.missingPackages.join("\n"); wrapMode: Text.WrapAnywhere; font.family: "Monospace"; font.pixelSize: 12 }
                Label { Layout.fillWidth: true; text: "Install Cheese for webcam testing, PulseAudio Volume Control for microphone selection, and local diagnostic utilities. The optional Qt preview module is not required. Bigbuddi will not replace your kernel, Jetson BSP, or Meeting SDK. Choosing No changes nothing."; wrapMode: Text.WordWrap }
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
        objectName: "mainStage"
        anchors.fill: parent
        MainTV {
            anchors.fill: parent
            enabled: root.currentTab === "home"
            wallpaperVisible: false; minimalChrome: true
            bottomInset: room.inMeeting ? meetingToolbar.height + 32 : 0
            showNonVideoParticipants: meetingToolbar.showNonVideoParticipants
            hideSelfView: meetingToolbar.hideSelfView
            animateReactions: meetingToolbar.animateReactions
            onJoinRequested: root.currentTab = "dial"
            onSetupRequested: root.currentTab = "pair"
        }
    }
    Rectangle {
        objectName: "navigationOverlay"
        anchors.fill: parent; color: "#99000000"; z: 30
        visible: root.currentTab !== "home"
        MouseArea { anchors.fill: parent; onClicked: root.currentTab = "home" }
        Rectangle {
            id: navigationPanel
            anchors.centerIn: parent
            width: Math.min(root.currentTab === "settings" ? 1040 : root.currentTab === "pair" ? 940 : 760, root.width - 32)
            height: Math.min(root.currentTab === "settings" ? 800 : root.currentTab === "pair" ? 600 : 860, root.height - 32)
            radius: 16; color: root.currentTab === "dial" ? "#232630" : "transparent"
            MouseArea { anchors.fill: parent }
            DialPad {
                objectName: "mainKeypad"
                anchors.fill: parent; anchors.topMargin: 32
                visible: root.currentTab === "dial" && !room.inMeeting
            }
            PairingView {
                anchors.fill: parent
                visible: root.currentTab === "pair" && !room.inMeeting
                onCloseRequested: root.currentTab = "home"
            }
            SettingsView {
                anchors.fill: parent
                visible: root.currentTab === "settings"
                onCloseRequested: root.currentTab = "home"
                onSetupRequested: root.currentTab = "pair"
                onAdvancedRequested: { root.currentTab = "home"; roomMenu.open() }
                onVisibleChanged: if (visible && !deviceDiagnostics.installing) deviceDiagnostics.refreshSupport()
            }
            ToolButton {
                anchors { right: parent.right; top: parent.top; margins: 8 }
                visible: root.currentTab === "dial"
                width: 32; height: 32; Accessible.name: "Back to lobby"
                contentItem: RoomIcon { kind: "close" }
                onClicked: root.currentTab = "home"
            }
        }
    }
    Button {
        id: settingsGear
        visible: !room.inMeeting
        enabled: root.currentTab === "home"
        objectName: "settingsGearButton"
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 20
        width: 118
        height: 46
        padding: 12
        z: 10
        text: "Settings"
        Accessible.name: text
        onClicked: root.currentTab = "settings"
        contentItem: RowLayout {
            spacing: 8
            RoomIcon { Layout.preferredWidth: 21; Layout.preferredHeight: 21; kind: "settings" }
            Text {
                Layout.fillWidth: true
                text: settingsGear.text
                color: BrandTheme.text
                font.pixelSize: 14
                font.weight: Font.DemiBold
            }
        }
        background: Rectangle {
            radius: 15
            color: settingsGear.hovered || settingsGear.down ? "#284577" : "#162a4f"
            border.color: settingsGear.visualFocus ? "#bfdaff" : "#597aaa"
        }
    }
    MeetingToolbar {
        id: meetingToolbar
        objectName: "meetingToolbar"
        anchors.horizontalCenter: parent.horizontalCenter; anchors.bottom: parent.bottom
        anchors.bottomMargin: 16
        width: Math.min(800, parent.width - 32)
        height: 76
        visible: room.inMeeting
        enabled: root.currentTab === "home"
        windowHeight: root.height
        z: 20
        onEndRequested: endMeetingDialog.open()
        onMoreRequested: meetingControlsDialog.open()
        onSettingsRequested: root.currentTab = "settings"
    }
    Shortcut { sequence: "Ctrl+,"; context: Qt.ApplicationShortcut; onActivated: root.currentTab = "settings" }
    Shortcut { sequence: "Ctrl+Shift+,"; context: Qt.ApplicationShortcut; onActivated: roomMenu.open() }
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
                    text: room.pairingSupported ? "Room pairing" : "Zoom authentication"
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
                            { name: "mainEndButton", label: "Leave meeting", action: "end" }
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
                                else if (modelData.action === "share") {
                                    roomMenu.close()
                                    meetingToolbar.requestScreenShare()
                                }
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
                    text: "Minimize Bigbuddi"
                    onClicked: { roomMenu.close(); room.minimizeWindow("main") }
                }
            }
        }
    }
}
