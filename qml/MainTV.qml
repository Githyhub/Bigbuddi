import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "components"

Rectangle {
    id: root
    anchors.fill: parent
    color: "#0B101B"

    // Wallpaper Background (Gradient Strides.jpg)
    Image {
        id: bgImage
        anchors.fill: parent
        source: room.backgroundImage
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        opacity: 0.95
    }

    // Subtle dark gradient vignette
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: Qt.rgba(0, 0, 0, 0.25) }
            GradientStop { position: 0.5; color: Qt.rgba(0, 0, 0, 0.10) }
            GradientStop { position: 1.0; color: Qt.rgba(0, 0, 0, 0.40) }
        }
    }

    Timer {
        id: clockTimer
        interval: 1000
        running: true
        repeat: true
        triggeredOnStart: true
        onTriggered: {
            var now = new Date()
            timeLabel.text = Qt.formatTime(now, "h:mm")
            dateLabel.text = Qt.formatDate(now, "ddd, MMM d").toUpperCase()
        }
    }

    // ==========================================
    // 1. TOP HEADER (Lobby: Room Name & Sharing Key)
    // ==========================================
    Item {
        id: topHeader
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 80
        visible: !room.inMeeting

        // Room Name (Top Left - exactly matching Image 1: ZoomRoom2)
        Text {
            anchors.left: parent.left
            anchors.leftMargin: 40
            anchors.verticalCenter: parent.verticalCenter
            text: room.roomName
            color: "#FFFFFF"
            font.pixelSize: 26
            font.bold: true
            font.family: "Segoe UI, -apple-system, Roboto, Helvetica, sans-serif"
            style: Text.Raised
            styleColor: Qt.rgba(0, 0, 0, 0.35)
        }

        // Sharing Key (Top Right - exactly matching Image 1: Sharing Key RPUEOO)
        Row {
            anchors.right: parent.right
            anchors.rightMargin: 40
            anchors.verticalCenter: parent.verticalCenter
            spacing: 16

            // Subtle diagnostic badge if backend error occurs
            Rectangle {
                visible: room.hasBackendError
                height: 32
                radius: 8
                width: errorTvRow.width + 16
                color: Qt.rgba(255/255, 82/255, 82/255, 0.25)
                border.color: "#FF5252"
                border.width: 1

                RowLayout {
                    id: errorTvRow
                    anchors.centerIn: parent
                    spacing: 6
                    Text { text: "⚠️"; font.pixelSize: 14 }
                    Text {
                        text: "Backend Issue (F12 / Tap for Log)"
                        color: "#FF8A80"
                        font.pixelSize: 12
                        font.bold: true
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: room.toggleDebugTerminal()
                }
            }

            Row {
                spacing: 8
                Text {
                    text: "Sharing Key"
                    color: Qt.rgba(1, 1, 1, 0.75)
                    font.pixelSize: 22
                    font.family: "Segoe UI, -apple-system, Roboto, Helvetica, sans-serif"
                }

                Text {
                    text: room.sharingKey
                    color: "#FFFFFF"
                    font.pixelSize: 22
                    font.bold: true
                    font.family: "Segoe UI, -apple-system, Roboto, Helvetica, sans-serif"
                }
            }
        }
    }

    // ==========================================
    // 2. CENTER FLOATING LOBBY CARD
    // ==========================================
    Rectangle {
        id: lobbyCard
        anchors.centerIn: parent
        width: 860
        height: 330
        radius: 20
        clip: true
        color: Qt.rgba(13/255, 23/255, 42/255, 0.78)
        border.color: Qt.rgba(1, 1, 1, 0.14)
        border.width: 1
        visible: !room.inMeeting

        // Drop shadow backing
        Rectangle {
            anchors.fill: parent
            radius: 20
            color: Qt.rgba(0, 0, 0, 0.35)
            z: -1
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 28
            spacing: 20

            // Top Header: Live Time, Date, and Room Availability Badge
            RowLayout {
                Layout.fillWidth: true
                spacing: 16

                RowLayout {
                    spacing: 16
                    Text {
                        id: timeLabel
                        text: "10:19"
                        color: "#FFFFFF"
                        font.pixelSize: 52
                        font.bold: true
                        font.family: "Segoe UI, -apple-system, Roboto, sans-serif"
                    }

                    ColumnLayout {
                        spacing: 2
                        Text {
                            id: dateLabel
                            text: "TUE, JUL 25"
                            color: "#94A3B8"
                            font.pixelSize: 14
                            font.bold: true
                            font.family: "Segoe UI, -apple-system, Roboto, sans-serif"
                        }
                        Text {
                            text: room.roomName
                            color: BrandTheme.zoomBlue
                            font.pixelSize: 12
                            font.bold: true
                        }
                    }
                }

                Item { Layout.fillWidth: true }

                // Available Room Status Badge
                Rectangle {
                    height: 36
                    radius: 18
                    color: Qt.rgba(0, 196/255, 140/255, 0.15)
                    border.color: BrandTheme.emeraldGreen
                    border.width: 1
                    implicitWidth: statusContentRow.width + 24

                    RowLayout {
                        id: statusContentRow
                        anchors.centerIn: parent
                        spacing: 8
                        Rectangle {
                            width: 8
                            height: 8
                            radius: 4
                            color: BrandTheme.emeraldGreen
                        }
                        Text {
                            text: "Room Available"
                            color: BrandTheme.emeraldGreen
                            font.pixelSize: 12
                            font.bold: true
                        }
                    }
                }
            }

            // Divider Line
            Rectangle {
                Layout.fillWidth: true
                height: 1
                color: Qt.rgba(1, 1, 1, 0.10)
            }

            // Bottom Actions Grid (3 Core Actions: Start Meeting, Join Meeting, Share Screen)
            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 20

                // Action 1: Start Instant Meeting
                Rectangle {
                    id: startCard
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: 14
                    color: startMouse.containsMouse ? Qt.rgba(1, 1, 1, 0.14) : Qt.rgba(1, 1, 1, 0.06)
                    border.color: startMouse.containsMouse ? BrandTheme.zoomBlue : Qt.rgba(1, 1, 1, 0.12)
                    border.width: startMouse.containsMouse ? 2 : 1

                    Behavior on color { ColorAnimation { duration: 150 } }

                    MouseArea {
                        id: startMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: room.startInstantMeeting()
                    }

                    ColumnLayout {
                        anchors.centerIn: parent
                        spacing: 10

                        Rectangle {
                            width: 64
                            height: 64
                            radius: 32
                            Layout.alignment: Qt.AlignHCenter
                            color: Qt.rgba(14/255, 113/255, 235/255, 0.25)
                            border.color: BrandTheme.zoomBlue
                            border.width: 2
                            Text {
                                anchors.centerIn: parent
                                text: "📹"
                                font.pixelSize: 26
                            }
                        }

                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: "Start Meeting"
                            color: "#FFFFFF"
                            font.pixelSize: 15
                            font.bold: true
                            font.family: "Segoe UI, -apple-system, Roboto, sans-serif"
                        }

                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: "Instant session"
                            color: "#94A3B8"
                            font.pixelSize: 11
                        }
                    }
                }

                // Action 2: Join a Meeting
                Rectangle {
                    id: joinCard
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: 14
                    color: joinMouse.containsMouse ? Qt.rgba(1, 1, 1, 0.14) : Qt.rgba(1, 1, 1, 0.06)
                    border.color: joinMouse.containsMouse ? BrandTheme.zoomBlue : Qt.rgba(1, 1, 1, 0.12)
                    border.width: joinMouse.containsMouse ? 2 : 1

                    Behavior on color { ColorAnimation { duration: 150 } }

                    MouseArea {
                        id: joinMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: room.joinMeeting("4920193847", "")
                    }

                    ColumnLayout {
                        anchors.centerIn: parent
                        spacing: 10

                        Rectangle {
                            width: 64
                            height: 64
                            radius: 32
                            Layout.alignment: Qt.AlignHCenter
                            color: Qt.rgba(1, 1, 1, 0.10)
                            border.color: Qt.rgba(1, 1, 1, 0.40)
                            border.width: 1
                            Text {
                                anchors.centerIn: parent
                                text: "➕"
                                font.pixelSize: 24
                            }
                        }

                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: "Join Meeting"
                            color: "#FFFFFF"
                            font.pixelSize: 15
                            font.bold: true
                            font.family: "Segoe UI, -apple-system, Roboto, sans-serif"
                        }

                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: "With Meeting ID"
                            color: "#94A3B8"
                            font.pixelSize: 11
                        }
                    }
                }

                // Action 3: Share Screen
                Rectangle {
                    id: shareCard
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: 14
                    color: shareMouse.containsMouse ? Qt.rgba(1, 1, 1, 0.14) : Qt.rgba(1, 1, 1, 0.06)
                    border.color: shareMouse.containsMouse ? BrandTheme.zoomBlue : Qt.rgba(1, 1, 1, 0.12)
                    border.width: shareMouse.containsMouse ? 2 : 1

                    Behavior on color { ColorAnimation { duration: 150 } }

                    MouseArea {
                        id: shareMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: room.toggleScreenShare()
                    }

                    ColumnLayout {
                        anchors.centerIn: parent
                        spacing: 10

                        Rectangle {
                            width: 64
                            height: 64
                            radius: 32
                            Layout.alignment: Qt.AlignHCenter
                            color: Qt.rgba(1, 1, 1, 0.10)
                            border.color: Qt.rgba(1, 1, 1, 0.40)
                            border.width: 1
                            Text {
                                anchors.centerIn: parent
                                text: "📤"
                                font.pixelSize: 24
                            }
                        }

                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: "Share Screen"
                            color: "#FFFFFF"
                            font.pixelSize: 15
                            font.bold: true
                            font.family: "Segoe UI, -apple-system, Roboto, sans-serif"
                        }

                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: "Wireless or HDMI"
                            color: "#94A3B8"
                            font.pixelSize: 11
                        }
                    }
                }
            }
        }
    }

    // ==========================================
    // 3. BOTTOM LOGO (Image 1: zoomrooms branding)
    // ==========================================
    Row {
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 36
        anchors.horizontalCenter: parent.horizontalCenter
        visible: !room.inMeeting
        spacing: 0

        Text {
            text: "zoom"
            color: "#2D8CFF"
            font.pixelSize: 34
            font.bold: true
            font.family: "Segoe UI, -apple-system, Roboto, sans-serif"
            opacity: 0.90
        }
        Text {
            text: "rooms"
            color: "#2D8CFF"
            font.pixelSize: 34
            font.weight: Font.Light
            font.family: "Segoe UI, -apple-system, Roboto, sans-serif"
            opacity: 0.85
        }
    }

    // ==========================================
    // 4. IN-MEETING CONFERENCE STAGE (When inside meeting)
    // ==========================================
    Item {
        id: meetingStage
        anchors.fill: parent
        visible: room.inMeeting

        // Floating In-Call Info Header
        Rectangle {
            id: meetingHeader
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            height: 56
            color: Qt.rgba(11/255, 16/255, 27/255, 0.85)
            border.color: Qt.rgba(1, 1, 1, 0.1)

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 24
                anchors.rightMargin: 24
                spacing: 16

                Text { text: "🔒"; font.pixelSize: 16 }

                Text {
                    text: room.meetingTopic.length > 0 ? room.meetingTopic : "Zoom Conference"
                    color: "#FFFFFF"
                    font.pixelSize: 17
                    font.bold: true
                }

                Rectangle {
                    width: 1
                    height: 20
                    color: Qt.rgba(1, 1, 1, 0.2)
                }

                Text {
                    text: "Meeting ID: " + room.meetingId
                    color: "#9AA0A6"
                    font.pixelSize: 14
                }

                Item { Layout.fillWidth: true }

                Text {
                    text: "👥 " + room.participantCount
                    color: "#FFFFFF"
                    font.pixelSize: 14
                    font.bold: true
                }

                Rectangle {
                    height: 32
                    width: 90
                    radius: 8
                    color: Qt.rgba(0, 0, 0, 0.4)
                    border.color: Qt.rgba(1, 1, 1, 0.15)

                    RowLayout {
                        anchors.centerIn: parent
                        spacing: 6
                        Text { text: "⏱"; font.pixelSize: 12 }
                        Text {
                            text: Math.floor(room.meetingDuration / 60) + ":" + ((room.meetingDuration % 60 < 10 ? "0" : "") + (room.meetingDuration % 60))
                            color: "#00E676"
                            font.pixelSize: 13
                            font.bold: true
                        }
                    }
                }
            }
        }

        // Live participant gallery driven by the native Meeting SDK.
        GridView {
            id: participantGallery
            anchors.top: meetingHeader.bottom
            anchors.bottom: parent.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.margins: 16
            clip: true
            model: room.participants
            interactive: contentHeight > height
            boundsBehavior: Flickable.StopAtBounds

            property int columnCount: count <= 1 ? 1 : (count <= 4 ? 2 : (count <= 9 ? 3 : 4))
            property int visibleRows: Math.max(1, Math.ceil(Math.min(count, 16) / columnCount))
            cellWidth: width / columnCount
            cellHeight: height / visibleRows

            delegate: Item {
                width: participantGallery.cellWidth
                height: participantGallery.cellHeight

                Rectangle {
                    anchors.fill: parent
                    anchors.margins: 6
                    radius: 14
                    clip: true
                    color: Qt.rgba(17/255, 24/255, 39/255, 0.90)
                    border.color: modelData.talking ? "#00E676" : Qt.rgba(255, 255, 255, 0.15)
                    border.width: modelData.talking ? 3 : 1

                    Image {
                        id: participantVideo
                        anchors.fill: parent
                        fillMode: Image.PreserveAspectCrop
                        asynchronous: true
                        cache: false
                        visible: modelData.videoOn && status === Image.Ready
                        sourceSize.width: 640
                        sourceSize.height: 360

                        function refreshFrame() {
                            if (meetingStage.visible && modelData.videoOn) {
                                source = "image://meetingvideo/" + modelData.userId + "?frame=" + Date.now()
                            } else {
                                source = ""
                            }
                        }

                        Component.onCompleted: refreshFrame()

                        Timer {
                            interval: 120
                            repeat: true
                            running: meetingStage.visible && modelData.videoOn
                            onTriggered: participantVideo.refreshFrame()
                        }
                    }

                    Text {
                        anchors.centerIn: parent
                        text: modelData.name.length > 0 ? modelData.name.charAt(0).toUpperCase() : "👤"
                        color: "#D9E2F2"
                        font.pixelSize: 64
                        font.bold: true
                        opacity: participantVideo.visible ? 0 : 0.65
                    }

                    // Participant Name & Audio Pill
                    Rectangle {
                        anchors.bottom: parent.bottom
                        anchors.left: parent.left
                        anchors.margins: 14
                        height: 30
                        radius: 8
                        color: Qt.rgba(0, 0, 0, 0.70)
                        width: tagRow.width + 18

                        RowLayout {
                            id: tagRow
                            anchors.centerIn: parent
                            spacing: 8
                            Text {
                                text: modelData.micOn ? "🎙" : "🔇"
                                font.pixelSize: 13
                            }
                            Text {
                                text: modelData.name
                                      + (modelData.isSelf ? " (You)" : "")
                                      + (modelData.role.length > 0 ? " · " + modelData.role : "")
                                color: "#FFFFFF"
                                font.pixelSize: 13
                                font.bold: true
                                elide: Text.ElideRight
                                maximumLineCount: 1
                            }
                        }
                    }
                }
            }
        }

        Text {
            anchors.centerIn: parent
            visible: room.participantCount === 0
            text: "Waiting for participant information…"
            color: "#D9E2F2"
            font.pixelSize: 20
        }
    }


    // Reaction Animation Receiver
    Connections {
        target: room
        function onReactionReceived(emoji) {
            var comp = Qt.createComponent("components/ReactionOverlay.qml")
            if (comp.status === Component.Ready) {
                comp.createObject(root, { "emoji": emoji, "x": root.width * 0.8 + (Math.random() * 80 - 40), "y": root.height - 100 })
            }
        }
    }

    // ==========================================
    // 6. BACKEND DIAGNOSTICS TERMINAL OVERLAY
    // Toggleable on TV via F12 or clicking the alert badge
    // ==========================================


    // Global Key Listener for diagnostics shortcut
    focus: true
    Keys.onPressed: (event) => {
        if (event.key === Qt.Key_F12 || (event.modifiers & Qt.ControlModifier && event.key === Qt.Key_D)) {
            room.toggleDebugTerminal()
            event.accepted = true
        }
    }
}
