import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Control {
    id: root
    objectName: "roomSettingsView"
    signal closeRequested()
    signal setupRequested()
    signal advancedRequested()

    property int selectedIndex: 0
    readonly property string selectedPage: pages[selectedIndex].label
    readonly property var pages: [
        { label: "General", icon: "general" },
        { label: "Microphone", icon: "audio" },
        { label: "Speaker", icon: "speaker" },
        { label: "Camera", icon: "video" },
        { label: "Displays", icon: "displays" },
        { label: "Statistics", icon: "statistics" },
        { label: "Network", icon: "network" },
        { label: "Help", icon: "help" },
        { label: "About", icon: "about" }
    ]
    readonly property bool compact: width < 640
    readonly property int sidebarWidth: compact ? 49 : 198
    readonly property color ink: "#12223e"
    readonly property color muted: "#52627a"
    readonly property color line: "#dae4f1"
    readonly property color blue: "#245de0"

    padding: 0
    palette.windowText: ink
    palette.text: ink
    palette.buttonText: ink
    palette.base: "white"
    palette.button: "#e8eef8"
    palette.highlight: blue
    palette.highlightedText: "white"
    background: Rectangle {
        radius: 23
        color: "#111f39"
        border.color: "#3f587e"
    }

    onVisibleChanged: if (!visible) deviceDiagnostics.stopMicTest()
    onSelectedPageChanged: {
        deviceDiagnostics.stopMicTest()
        if (pageScroll && pageScroll.contentItem)
            pageScroll.contentItem.contentY = 0
    }

    component SettingsCard: Control {
        default property alias rows: body.data
        Layout.fillWidth: true
        padding: root.compact ? 14 : 20
        implicitHeight: implicitContentHeight + topPadding + bottomPadding
        background: Rectangle { radius: 14; color: "white"; border.color: root.line }
        contentItem: ColumnLayout { id: body; spacing: 12 }
    }

    component FieldTitle: Text {
        Layout.fillWidth: true
        color: root.ink
        font.pixelSize: 15
        font.weight: Font.DemiBold
        wrapMode: Text.WordWrap
        textFormat: Text.PlainText
    }

    component DetailText: Text {
        Layout.fillWidth: true
        color: root.muted
        font.pixelSize: 14
        wrapMode: Text.Wrap
        textFormat: Text.PlainText
    }

    component SecondaryAction: Button {
        id: action
        implicitHeight: 38
        leftPadding: 12
        rightPadding: 12
        contentItem: Text {
            text: action.text
            font.pixelSize: 13
            font.weight: Font.DemiBold
            color: action.enabled ? "#204a9f" : "#68778b"
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle {
            radius: 8
            color: action.hovered || action.down ? "#dde9ff" : "#edf3fe"
            border.color: action.visualFocus ? root.blue : "#dbe7fa"
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 7
        spacing: 7

        ColumnLayout {
            objectName: "settingsSidebar"
            Layout.minimumWidth: root.sidebarWidth
            Layout.preferredWidth: root.sidebarWidth
            Layout.maximumWidth: root.sidebarWidth
            Layout.fillHeight: true
            Layout.topMargin: 11
            Layout.leftMargin: root.compact ? 0 : 10
            Layout.bottomMargin: 8
            spacing: 14

            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: root.compact ? 7 : 2
                spacing: 10
                Rectangle {
                    Layout.preferredWidth: 36
                    Layout.preferredHeight: 36
                    radius: 11
                    color: "#2a57a4"
                    RoomIcon { anchors.centerIn: parent; width: 22; height: 22; kind: "settings" }
                }
                Text {
                    Layout.fillWidth: true
                    visible: !root.compact
                    text: "Settings"
                    color: "white"
                    font.pixelSize: 19
                    font.weight: Font.DemiBold
                }
            }

            ScrollView {
                id: navScroll
                Layout.fillWidth: true
                Layout.fillHeight: true
                contentWidth: availableWidth
                clip: true
                ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

                Column {
                    width: navScroll.availableWidth
                    spacing: 4
                    Repeater {
                        model: root.pages
                        delegate: Button {
                            id: nav
                            objectName: "settingsNav" + modelData.label
                            readonly property bool selected: root.selectedIndex === index
                            width: parent.width
                            height: 46
                            leftPadding: root.compact ? 0 : 12
                            rightPadding: leftPadding
                            Accessible.name: modelData.label
                            onClicked: root.selectedIndex = index
                            background: Rectangle {
                                radius: 9
                                color: nav.selected ? root.blue : nav.hovered ? "#233859" : "transparent"
                                border.color: nav.visualFocus ? "#b9d2ff" : "transparent"
                            }
                            contentItem: Item {
                                RoomIcon {
                                    id: navIcon
                                    width: 22
                                    height: 22
                                    anchors.verticalCenter: parent.verticalCenter
                                    x: root.compact ? (parent.width - width) / 2 : 0
                                    kind: modelData.icon
                                    strokeColor: nav.selected ? "white" : "#b8cbeb"
                                }
                                Text {
                                    visible: !root.compact
                                    anchors.left: navIcon.right
                                    anchors.leftMargin: 12
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: modelData.label
                                    color: nav.selected ? "white" : "#d7e4f8"
                                    font.pixelSize: 14
                                    font.weight: nav.selected ? Font.DemiBold : Font.Normal
                                }
                            }
                            ToolTip.visible: nav.hovered && root.compact
                            ToolTip.text: modelData.label
                        }
                    }
                }
            }
        }

        Rectangle {
            objectName: "settingsPagePanel"
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 17
            gradient: Gradient {
                GradientStop { position: 0; color: "#edf4ff" }
                GradientStop { position: 1; color: "#f7f9fd" }
            }

            ColumnLayout {
                anchors.fill: parent
                spacing: 0

                RowLayout {
                    Layout.fillWidth: true
                    Layout.margins: root.compact ? 13 : 24
                    spacing: root.compact ? 10 : 15

                    Rectangle {
                        Layout.preferredWidth: root.compact ? 36 : 48
                        Layout.preferredHeight: width
                        radius: 12
                        color: "#dce9ff"
                        RoomIcon {
                            anchors.centerIn: parent
                            width: root.compact ? 21 : 27
                            height: width
                            kind: root.pages[root.selectedIndex].icon
                            strokeColor: "#2452b2"
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        text: root.selectedPage
                        color: root.ink
                        font.pixelSize: root.compact ? 22 : 30
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                    }
                    ToolButton {
                        id: closeButton
                        objectName: "closeSettingsButton"
                        Layout.preferredWidth: 36
                        Layout.preferredHeight: 36
                        padding: 7
                        Accessible.name: "Close settings"
                        onClicked: root.closeRequested()
                        contentItem: RoomIcon { kind: "close"; strokeColor: root.muted }
                        background: Rectangle {
                            radius: 10
                            color: closeButton.hovered ? "#dce9ff" : "white"
                            border.color: closeButton.visualFocus ? root.blue : root.line
                        }
                    }
                }

                ScrollView {
                    id: pageScroll
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    leftPadding: root.compact ? 13 : 24
                    rightPadding: leftPadding
                    bottomPadding: leftPadding
                    contentWidth: availableWidth
                    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                    clip: true

                    ColumnLayout {
                        width: pageScroll.availableWidth
                        spacing: 14

                        SettingsCard {
                            visible: root.selectedPage === "General"
                            FieldTitle { text: "Room name" }
                            TextField {
                                objectName: "settingsRoomName"
                                Layout.fillWidth: true
                                Layout.preferredHeight: 42
                                leftPadding: 12
                                text: room.roomName
                                selectByMouse: true
                                onEditingFinished: room.setRoomName(text)
                                background: Rectangle {
                                    radius: 8
                                    color: "#f7faff"
                                    border.color: parent.activeFocus ? root.blue : root.line
                                }
                            }
                        }
                        SettingsCard {
                            visible: root.selectedPage === "General"
                            FieldTitle { text: "Account" }
                            DetailText { text: room.oauthStatus; visible: text.length > 0 }
                            RoomActionButton {
                                text: room.oauthAuthorized ? "Manage account" : "Sign in"
                                onClicked: root.setupRequested()
                            }
                        }
                        SecondaryAction {
                            visible: root.selectedPage === "General"
                            text: "Minimize Bigbuddi"
                            onClicked: room.minimizeWindow("main")
                        }

                        SettingsCard {
                            visible: root.selectedPage === "Microphone"
                            FieldTitle { text: "Source" }
                            ComboBox {
                                id: micSource
                                objectName: "settingsMicSource"
                                Layout.fillWidth: true
                                model: deviceDiagnostics.microphones
                                textRole: "label"
                                enabled: !deviceDiagnostics.micRunning && !room.inMeeting
                            }
                            FieldTitle { text: "Input level"; Layout.topMargin: 6 }
                            ProgressBar { Layout.fillWidth: true; from: 0; to: 100; value: deviceDiagnostics.micLevel }
                            DetailText { text: deviceDiagnostics.micStatus; visible: text.length > 0 }
                            RoomActionButton {
                                objectName: "settingsMicTestButton"
                                text: deviceDiagnostics.micRunning ? "Stop microphone test" : "Test microphone"
                                enabled: !room.inMeeting && !deviceDiagnostics.installing && (deviceDiagnostics.micRunning || (deviceDiagnostics.micSupportReady && deviceDiagnostics.microphones.length > 0))
                                onClicked: deviceDiagnostics.micRunning ? deviceDiagnostics.stopMicTest() : deviceDiagnostics.startMicTest(micSource.currentIndex)
                            }
                        }
                        SettingsCard {
                            visible: root.selectedPage === "Microphone"
                            FieldTitle { text: "Meeting microphone" }
                            DetailText { text: "Choose the meeting microphone in Volume Control. The input meter tests the selected source without saving audio." }
                            SecondaryAction {
                                text: "Open input device settings"
                                enabled: deviceDiagnostics.pavucontrolReady
                                onClicked: deviceDiagnostics.openAudioSettings()
                            }
                        }

                        SettingsCard {
                            visible: root.selectedPage === "Speaker"
                            FieldTitle { text: "Volume" }
                            RowLayout {
                                Layout.fillWidth: true
                                RoomIcon { Layout.preferredWidth: 22; Layout.preferredHeight: 22; kind: "speaker"; strokeColor: root.muted }
                                Slider {
                                    objectName: "settingsSpeakerVolume"
                                    Layout.fillWidth: true
                                    from: 0
                                    to: 100
                                    value: room.speakerVolume
                                    onMoved: room.setSpeakerVolume(Math.round(value))
                                }
                                Text { text: room.speakerVolume + "%"; color: root.ink; font.pixelSize: 14 }
                            }
                            RoomActionButton { objectName: "settingsSpeakerTestButton"; text: "Test speaker"; onClicked: room.testSpeakerTone() }
                        }
                        SettingsCard {
                            visible: root.selectedPage === "Speaker"
                            FieldTitle { text: "Output device" }
                            DetailText { text: "System default output" }
                            SecondaryAction {
                                text: "Choose output device"
                                enabled: deviceDiagnostics.pavucontrolReady
                                onClicked: deviceDiagnostics.openAudioSettings()
                            }
                        }

                        SettingsCard {
                            visible: root.selectedPage === "Camera"
                            FieldTitle { text: "Source" }
                            DetailText { text: "System default camera" }
                            DetailText { text: "Choose the camera and resolution in the camera test window. Close that window before joining a meeting." }
                            RoomActionButton {
                                objectName: "settingsCameraTestButton"
                                text: "Open camera test"
                                enabled: deviceDiagnostics.cheeseReady && !room.inMeeting && !deviceDiagnostics.installing
                                onClicked: deviceDiagnostics.openCameraTest()
                            }
                        }
                        SettingsCard {
                            visible: root.selectedPage === "Camera" && deviceDiagnostics.driverStatus.length > 0
                            FieldTitle { text: "Driver status" }
                            DetailText { text: deviceDiagnostics.driverStatus }
                        }

                        SettingsCard {
                            visible: root.selectedPage === "Displays"
                            Switch {
                                objectName: "settingsKioskToggle"
                                text: "Fullscreen kiosk mode"
                                checked: room.kioskMode
                                onToggled: room.setKioskMode(checked)
                            }
                            DetailText { text: "The lobby, meeting video and controls share the primary display." }
                        }

                        GridLayout {
                            Layout.fillWidth: true
                            visible: root.selectedPage === "Statistics"
                            columns: root.compact ? 2 : 3
                            rowSpacing: 12
                            columnSpacing: 12

                            Repeater {
                                model: [
                                    { label: "Meeting", value: room.inMeeting ? "In progress" : "Idle" },
                                    { label: "Participants", value: room.participantCount.toString() },
                                    { label: "Duration", value: Math.floor(room.meetingDuration / 60) + " minutes" },
                                    { label: "Video", value: room.videoMuted ? "Off" : "On" },
                                    { label: "Sharing", value: room.screenSharing ? "Active" : "Off" }
                                ]
                                delegate: SettingsCard {
                                    Layout.minimumWidth: 0
                                    Layout.preferredWidth: 1
                                    Layout.fillHeight: true
                                    DetailText { text: modelData.label }
                                    FieldTitle { text: modelData.value; font.pixelSize: root.compact ? 16 : 21 }
                                }
                            }
                        }
                        SettingsCard {
                            visible: root.selectedPage === "Statistics" && room.participantVideoStatus.length > 0
                            FieldTitle { text: "Participant video" }
                            DetailText { text: room.participantVideoStatus }
                        }

                        SettingsCard {
                            visible: root.selectedPage === "Network"
                            FieldTitle { text: "Local IP address" }
                            DetailText { text: room.ipAddress.length ? room.ipAddress : "Not available"; font.family: "monospace" }
                        }
                        SettingsCard {
                            visible: root.selectedPage === "Network"
                            FieldTitle { text: "Control connection" }
                            DetailText { text: room.zrcStatus }
                            DetailText { text: "A local address does not verify internet access. Open backend logs for connection diagnostics." }
                            SecondaryAction { text: "Backend logs"; onClicked: backendConsole.showWindow() }
                        }

                        SettingsCard {
                            visible: root.selectedPage === "Help"
                            Flow {
                                Layout.fillWidth: true
                                spacing: 8
                                SecondaryAction { text: "Backend logs"; onClicked: backendConsole.showWindow() }
                                SecondaryAction {
                                    objectName: "settingsAdvancedButton"
                                    text: "Advanced controls"
                                    onClicked: root.advancedRequested()
                                }
                                SecondaryAction { text: "Account setup"; onClicked: root.setupRequested() }
                            }
                        }
                        DeviceChecks { Layout.fillWidth: true; visible: root.selectedPage === "Help"; lightSurface: true }

                        SettingsCard {
                            visible: root.selectedPage === "About"
                            FieldTitle { text: "Bigbuddi"; font.pixelSize: 22 }
                            DetailText { text: "Native meeting appliance" }
                            DetailText { text: "Connection: " + room.backendMode }
                        }
                    }
                }
            }
        }
    }
}
