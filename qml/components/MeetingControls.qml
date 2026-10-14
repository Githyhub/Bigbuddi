import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    anchors.fill: parent
    color: "transparent"

    property string activeModal: "" // "security", "view", "camera", "participants", "more", "end"

    // Tablet outer bezel accent (Neat Pad styling)
    Rectangle {
        anchors.fill: parent
        color: "transparent"
        border.color: BrandTheme.border
        border.width: 1
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 28
        spacing: 20

        // ==========================================
        // 1. TOP BAR (Shield + Room Name + Settings)
        // ==========================================
        Item {
            Layout.fillWidth: true
            height: 44

            // Left: Encryption status badge
            Row {
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                spacing: 8

                Rectangle {
                    width: 26
                    height: 26
                    radius: 13
                    color: BrandTheme.text

                    Text {
                        anchors.centerIn: parent
                        text: "✓"
                        color: BrandTheme.primaryText
                        font.pixelSize: 15
                        font.bold: true
                    }
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: room.meetingLocked ? "Meeting Locked" : "Encrypted"
                    color: BrandTheme.text
                    font.pixelSize: 13
                    font.bold: true
                }
            }

            // Center: Room / Meeting Title
            Text {
                anchors.centerIn: parent
                text: room.meetingTopic.length > 0 ? room.meetingTopic : (room.roomName + " Meeting")
                color: BrandTheme.text
                font.pixelSize: 18
                font.bold: true
                font.family: "Segoe UI, -apple-system, Roboto, sans-serif"
            }

            // Right: Settings Gear Icon
            Button {
                id: settingsBtn
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                implicitWidth: 40
                implicitHeight: 40

                contentItem: Text {
                    text: "⚙"
                    font.pixelSize: 22
                    color: BrandTheme.text
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }

                background: Rectangle {
                    radius: 20
                    color: settingsBtn.hovered ? BrandTheme.fieldTint : "transparent"
                }

                onClicked: root.activeModal = (root.activeModal === "settings" ? "" : "settings")
            }
        }

        Item { Layout.fillHeight: true; Layout.preferredHeight: 10 }

        // ==========================================
        // 2. UPPER ROW: 3 PRIMARY LARGE BUTTONS (Image 2)
        // ==========================================
        Row {
            Layout.alignment: Qt.AlignHCenter
            spacing: 56

            // (1) MUTE / UNMUTE AUDIO
            Item {
                width: 90
                height: 110

                MouseArea {
                    id: audioArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: room.toggleAudio()

                    Column {
                        anchors.centerIn: parent
                        spacing: 10

                        Rectangle {
                            width: 76
                            height: 76
                            radius: 38
                            anchors.horizontalCenter: parent.horizontalCenter
                            color: room.audioMuted ? BrandTheme.primary : (audioArea.containsMouse ? BrandTheme.background : BrandTheme.fieldTint)

                            Text {
                                anchors.centerIn: parent
                                text: room.audioMuted ? "🔇" : "🎙"
                                color: room.audioMuted ? BrandTheme.primaryText : BrandTheme.text
                                font.pixelSize: 30
                            }
                        }

                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: room.audioMuted ? "Unmute" : "Mute"
                            color: room.audioMuted ? BrandTheme.text : BrandTheme.text
                            font.pixelSize: 13
                            font.bold: true
                            font.family: "Segoe UI, -apple-system, Roboto, sans-serif"
                        }
                    }
                }
            }

            // (2) START / STOP VIDEO
            Item {
                width: 90
                height: 110

                MouseArea {
                    id: videoArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: room.toggleVideo()

                    Column {
                        anchors.centerIn: parent
                        spacing: 10

                        Rectangle {
                            width: 76
                            height: 76
                            radius: 38
                            anchors.horizontalCenter: parent.horizontalCenter
                            color: room.videoMuted ? BrandTheme.primary : (videoArea.containsMouse ? BrandTheme.background : BrandTheme.fieldTint)

                            Text {
                                anchors.centerIn: parent
                                text: room.videoMuted ? "🚫" : "📹"
                                color: room.videoMuted ? BrandTheme.primaryText : BrandTheme.text
                                font.pixelSize: 30
                            }
                        }

                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: room.videoMuted ? "Start Video" : "Stop Video"
                            color: room.videoMuted ? BrandTheme.text : BrandTheme.text
                            font.pixelSize: 13
                            font.bold: true
                            font.family: "Segoe UI, -apple-system, Roboto, sans-serif"
                        }
                    }
                }
            }

            // (3) SHARE CONTENT
            Item {
                width: 90
                height: 110

                MouseArea {
                    id: shareArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: room.toggleScreenShare()

                    Column {
                        anchors.centerIn: parent
                        spacing: 10

                        Rectangle {
                            width: 76
                            height: 76
                            radius: 38
                            anchors.horizontalCenter: parent.horizontalCenter
                            color: room.screenSharing ? BrandTheme.primary : (shareArea.containsMouse ? BrandTheme.accent : BrandTheme.primary)

                            Text {
                                anchors.centerIn: parent
                                text: room.screenSharing ? "⏹" : "↑"
                                color: BrandTheme.primaryText
                                font.pixelSize: 32
                                font.bold: true
                            }
                        }

                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: room.screenSharing ? "Stop Share" : "Share Content"
                            color: room.screenSharing ? BrandTheme.text : BrandTheme.text
                            font.pixelSize: 13
                            font.bold: true
                            font.family: "Segoe UI, -apple-system, Roboto, sans-serif"
                        }
                    }
                }
            }
        }

        Item { Layout.fillHeight: true; Layout.preferredHeight: 15 }

        // ==========================================
        // 3. MIDDLE ROW: 7 UTILITY BUTTONS (Image 2)
        // ==========================================
        Row {
            Layout.alignment: Qt.AlignHCenter
            spacing: 26

            // (1) Security
            Item {
                width: 68
                height: 84
                MouseArea {
                    id: secArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.activeModal = (root.activeModal === "security" ? "" : "security")

                    Column {
                        anchors.centerIn: parent
                        spacing: 8
                        Rectangle {
                            width: 52
                            height: 52
                            radius: 26
                            anchors.horizontalCenter: parent.horizontalCenter
                            color: root.activeModal === "security" ? BrandTheme.primary : (secArea.containsMouse ? BrandTheme.background : BrandTheme.fieldTint)
                            Text {
                                anchors.centerIn: parent
                                text: "🛡"
                                color: root.activeModal === "security" ? BrandTheme.primaryText : BrandTheme.text
                                font.pixelSize: 22
                            }
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: "Security"
                            color: root.activeModal === "security" ? BrandTheme.text : BrandTheme.text
                            font.pixelSize: 12
                            font.bold: true
                        }
                    }
                }
            }

            // (2) View
            Item {
                width: 68
                height: 84
                MouseArea {
                    id: viewArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.activeModal = (root.activeModal === "view" ? "" : "view")

                    Column {
                        anchors.centerIn: parent
                        spacing: 8
                        Rectangle {
                            width: 52
                            height: 52
                            radius: 26
                            anchors.horizontalCenter: parent.horizontalCenter
                            color: root.activeModal === "view" ? BrandTheme.primary : (viewArea.containsMouse ? BrandTheme.background : BrandTheme.fieldTint)
                            Text {
                                anchors.centerIn: parent
                                text: "🗖"
                                color: root.activeModal === "view" ? BrandTheme.primaryText : BrandTheme.text
                                font.pixelSize: 22
                            }
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: "View"
                            color: root.activeModal === "view" ? BrandTheme.text : BrandTheme.text
                            font.pixelSize: 12
                            font.bold: true
                        }
                    }
                }
            }

            // (3) Camera Control
            Item {
                width: 68
                height: 84
                MouseArea {
                    id: camArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.activeModal = (root.activeModal === "camera" ? "" : "camera")

                    Column {
                        anchors.centerIn: parent
                        spacing: 8
                        Rectangle {
                            width: 52
                            height: 52
                            radius: 26
                            anchors.horizontalCenter: parent.horizontalCenter
                            color: root.activeModal === "camera" ? BrandTheme.primary : (camArea.containsMouse ? BrandTheme.background : BrandTheme.fieldTint)
                            Text {
                                anchors.centerIn: parent
                                text: "✥"
                                font.pixelSize: 24
                            }
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: "Camera Control"
                            color: root.activeModal === "camera" ? BrandTheme.text : BrandTheme.text
                            font.pixelSize: 11
                            font.bold: true
                        }
                    }
                }
            }

            // (4) Participants
            Item {
                width: 68
                height: 84
                MouseArea {
                    id: partArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.activeModal = (root.activeModal === "participants" ? "" : "participants")

                    Column {
                        anchors.centerIn: parent
                        spacing: 8
                        Item {
                            width: 52
                            height: 52
                            anchors.horizontalCenter: parent.horizontalCenter

                            Rectangle {
                                anchors.fill: parent
                                radius: 26
                                color: root.activeModal === "participants" ? BrandTheme.primary : (partArea.containsMouse ? BrandTheme.background : BrandTheme.fieldTint)
                                Text {
                                    anchors.centerIn: parent
                                    text: "👥"
                                color: root.activeModal === "participants" ? BrandTheme.primaryText : BrandTheme.text
                                    font.pixelSize: 22
                                }
                            }

                            // Count Badge
                            Rectangle {
                                anchors.top: parent.top
                                anchors.right: parent.right
                                width: 18
                                height: 18
                                radius: 9
                                color: BrandTheme.text
                                border.color: BrandTheme.primaryText
                                border.width: 1

                                Text {
                                    anchors.centerIn: parent
                                    text: room.participantCount
                                    color: BrandTheme.primaryText
                                    font.pixelSize: 10
                                    font.bold: true
                                }
                            }
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: "Participants"
                            color: root.activeModal === "participants" ? BrandTheme.text : BrandTheme.text
                            font.pixelSize: 12
                            font.bold: true
                        }
                    }
                }
            }

            // (5) Chat
            Item {
                width: 68
                height: 84
                MouseArea {
                    id: chatArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.activeModal = (root.activeModal === "chat" ? "" : "chat")

                    Column {
                        anchors.centerIn: parent
                        spacing: 8
                        Rectangle {
                            width: 52
                            height: 52
                            radius: 26
                            anchors.horizontalCenter: parent.horizontalCenter
                            color: root.activeModal === "chat" ? BrandTheme.primary : (chatArea.containsMouse ? BrandTheme.background : BrandTheme.fieldTint)
                            Text {
                                anchors.centerIn: parent
                                text: "💬"
                                color: root.activeModal === "chat" ? BrandTheme.primaryText : BrandTheme.text
                                font.pixelSize: 22
                            }
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: "Chat"
                            color: root.activeModal === "chat" ? BrandTheme.text : BrandTheme.text
                            font.pixelSize: 12
                            font.bold: true
                        }
                    }
                }
            }

            // (6) Record
            Item {
                width: 68
                height: 84
                MouseArea {
                    id: recArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: room.toggleRecording()

                    Column {
                        anchors.centerIn: parent
                        spacing: 8
                        Rectangle {
                            width: 52
                            height: 52
                            radius: 26
                            anchors.horizontalCenter: parent.horizontalCenter
                            color: room.recording ? BrandTheme.fieldTint : (recArea.containsMouse ? BrandTheme.background : BrandTheme.fieldTint)
                            border.color: room.recording ? BrandTheme.primary : "transparent"
                            border.width: room.recording ? 2 : 0

                            Text {
                                anchors.centerIn: parent
                                text: "⏺"
                                color: room.recording ? BrandTheme.text : BrandTheme.text
                                font.pixelSize: 22
                            }
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: room.recording ? "Recording" : "Record"
                            color: room.recording ? BrandTheme.text : BrandTheme.text
                            font.pixelSize: 12
                            font.bold: true
                        }
                    }
                }
            }

            // (7) More
            Item {
                width: 68
                height: 84
                MouseArea {
                    id: moreArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.activeModal = (root.activeModal === "more" ? "" : "more")

                    Column {
                        anchors.centerIn: parent
                        spacing: 8
                        Rectangle {
                            width: 52
                            height: 52
                            radius: 26
                            anchors.horizontalCenter: parent.horizontalCenter
                            color: root.activeModal === "more" ? BrandTheme.primary : (moreArea.containsMouse ? BrandTheme.background : BrandTheme.fieldTint)
                            Text {
                                anchors.centerIn: parent
                                text: "⋯"
                                font.pixelSize: 26
                                font.bold: true
                                color: root.activeModal === "more" ? BrandTheme.primaryText : BrandTheme.text
                            }
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: "More"
                            color: root.activeModal === "more" ? BrandTheme.text : BrandTheme.text
                            font.pixelSize: 12
                            font.bold: true
                        }
                    }
                }
            }
        }

        Item { Layout.fillHeight: true; Layout.preferredHeight: 15 }

        // ==========================================
        // 4. BOTTOM BAR: END BUTTON & VOLUME (Image 2)
        // ==========================================
        Item {
            Layout.fillWidth: true
            height: 90

            // Left: Device label (Neat Pad • Zoom Rooms Controller)
            Text {
                anchors.left: parent.left
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 8
                text: "OpenRoom • Meeting controls"
                color: BrandTheme.text
                font.pixelSize: 12
                font.bold: true
            }

            // Center/Right Controls: End Button & Volume Capsule
            Row {
                anchors.centerIn: parent
                spacing: 28

                // End meeting button
                Item {
                    width: 70
                    height: 80

                    MouseArea {
                        id: endBtnArea
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.activeModal = "end"

                        Column {
                            anchors.centerIn: parent
                            spacing: 6

                            Rectangle {
                                width: 56
                                height: 56
                                radius: 28
                                anchors.horizontalCenter: parent.horizontalCenter
                                color: endBtnArea.containsMouse ? BrandTheme.accent : BrandTheme.primary

                                Text {
                                    anchors.centerIn: parent
                                    text: "🚪"
                                color: BrandTheme.primaryText
                                    font.pixelSize: 24
                                }
                            }

                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: "End"
                                color: BrandTheme.text
                                font.pixelSize: 12
                                font.bold: true
                            }
                        }
                    }
                }

                // Speaker Volume Pill
                Rectangle {
                    width: 230
                    height: 48
                    radius: 24
                    color: BrandTheme.fieldTint
                    anchors.verticalCenter: parent.verticalCenter

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 16
                        anchors.rightMargin: 16
                        spacing: 12

                        Text { text: "🔈"; font.pixelSize: 16 }

                        Slider {
                            id: volSlider
                            Layout.fillWidth: true
                            from: 0
                            to: 100
                            value: room.speakerVolume
                            stepSize: 1
                            onMoved: room.setSpeakerVolume(Math.round(volSlider.value))
                        }

                        Text { text: "🔊"; font.pixelSize: 16 }
                    }
                }
            }
        }
    }

    // ==========================================
    // 5. INTERACTIVE POPUPS & MODALS
    // ==========================================

    // Security Modal
    Rectangle {
        anchors.centerIn: parent
        width: 320
        height: 180
        radius: 16
        color: BrandTheme.dialogTint
        border.color: BrandTheme.lineColor
        border.width: 1
        visible: root.activeModal === "security"
        z: 10

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 20
            spacing: 12

            Text { text: "Security Options"; font.bold: true; font.pixelSize: 16; color: BrandTheme.text }

            Button {
                Layout.fillWidth: true
                text: room.meetingLocked ? "🔓 Unlock Meeting" : "🔒 Lock Meeting"
                onClicked: { room.toggleMeetingLock(); root.activeModal = ""; }
            }

            Button {
                Layout.fillWidth: true
                text: room.waitingRoomEnabled ? "✓ Disable Waiting Room" : "Enable Waiting Room"
                onClicked: { room.toggleWaitingRoom(); root.activeModal = ""; }
            }

            Button {
                Layout.fillWidth: true
                text: "Close"
                onClicked: root.activeModal = ""
            }
        }
    }

    // Layout View Modal
    Rectangle {
        anchors.centerIn: parent
        width: 320
        height: 220
        radius: 16
        color: BrandTheme.dialogTint
        border.color: BrandTheme.lineColor
        border.width: 1
        visible: root.activeModal === "view"
        z: 10

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 20
            spacing: 12

            Text { text: "Change participant layout"; font.bold: true; font.pixelSize: 16; color: BrandTheme.text }

            Button {
                Layout.fillWidth: true
                text: "⊞ Gallery View"
                highlighted: room.layoutMode === "gallery"
                onClicked: { room.setLayoutMode("gallery"); root.activeModal = ""; }
            }

            Button {
                Layout.fillWidth: true
                text: "👤 Speaker View"
                highlighted: room.layoutMode === "speaker"
                onClicked: { room.setLayoutMode("speaker"); root.activeModal = ""; }
            }

            Button {
                Layout.fillWidth: true
                text: "🖥 Share Focus"
                highlighted: room.layoutMode === "share"
                onClicked: { room.setLayoutMode("share"); root.activeModal = ""; }
            }

            Button {
                Layout.fillWidth: true
                text: "Close"
                onClicked: root.activeModal = ""
            }
        }
    }

    // Camera Control (PTZ) Modal
    Rectangle {
        anchors.centerIn: parent
        width: 360
        height: 260
        radius: 16
        color: BrandTheme.dialogTint
        border.color: BrandTheme.lineColor
        border.width: 1
        visible: root.activeModal === "camera"
        z: 10

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 20
            spacing: 12

            Text { text: "Camera Control (PTZ Presets)"; font.bold: true; font.pixelSize: 16; color: BrandTheme.text }

            RowLayout {
                Layout.fillWidth: true
                Button { Layout.fillWidth: true; text: "Preset 1\n(Wide)"; onClicked: room.recallCameraPreset(1) }
                Button { Layout.fillWidth: true; text: "Preset 2\n(Podium)"; onClicked: room.recallCameraPreset(2) }
                Button { Layout.fillWidth: true; text: "Preset 3\n(Table)"; onClicked: room.recallCameraPreset(3) }
            }

            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                spacing: 10
                Button { text: "⬅ Left"; onClicked: room.triggerPTZ("pan_left") }
                Button { text: "⬆ Up"; onClicked: room.triggerPTZ("tilt_up") }
                Button { text: "⬇ Down"; onClicked: room.triggerPTZ("tilt_down") }
                Button { text: "➡ Right"; onClicked: room.triggerPTZ("pan_right") }
            }

            Button {
                Layout.fillWidth: true
                text: "Done"
                onClicked: root.activeModal = ""
            }
        }
    }

    // Participants Drawer
    Rectangle {
        anchors.centerIn: parent
        width: 360
        height: 280
        radius: 16
        color: BrandTheme.dialogTint
        border.color: BrandTheme.lineColor
        border.width: 1
        visible: root.activeModal === "participants"
        z: 10

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 20
            spacing: 10

            RowLayout {
                Text { text: "Participants (" + room.participantCount + ")"; font.bold: true; font.pixelSize: 16; color: BrandTheme.text }
                Item { Layout.fillWidth: true }
                Button { text: "✕"; implicitWidth: 32; implicitHeight: 32; onClicked: root.activeModal = "" }
            }

            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: room.participants
                delegate: RowLayout {
                    width: parent.width
                    height: 36
                    Text {
                        text: "👤 " + modelData.name
                              + (modelData.isSelf ? " (You)" : "")
                              + (modelData.role.length > 0 ? " · " + modelData.role : "")
                        font.pixelSize: 13
                        color: BrandTheme.text
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    Text { text: modelData.micOn ? "🎙" : "🔇"; font.pixelSize: 14 }
                }
            }

            Button {
                Layout.fillWidth: true
                text: "🔇 Mute All Attendees"
                contentItem: Text { text: "🔇 Mute All Attendees"; color: BrandTheme.primary; font.bold: true; horizontalAlignment: Text.AlignHCenter }
                onClicked: room.muteAllParticipants()
            }
        }
    }

    // More / Reactions Modal
    Rectangle {
        anchors.centerIn: parent
        width: 340
        height: 180
        radius: 16
        color: BrandTheme.dialogTint
        border.color: BrandTheme.lineColor
        border.width: 1
        visible: root.activeModal === "more"
        z: 10

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 20
            spacing: 14

            Text { text: "Meeting reactions"; font.bold: true; font.pixelSize: 14; color: BrandTheme.text }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Repeater {
                    model: ["👍", "👏", "❤️", "🎉", "✋"]
                    Button {
                        Layout.fillWidth: true
                        implicitHeight: 46
                        text: modelData
                        font.pixelSize: 22
                        onClicked: {
                            room.sendReaction(modelData)
                            root.activeModal = ""
                        }
                    }
                }
            }

            Button {
                Layout.fillWidth: true
                text: "🔊 Run Speaker Audio Checkup Tone"
                onClicked: { room.testSpeakerTone(); root.activeModal = ""; }
            }
        }
    }

    // End Meeting Confirmation Modal (Official Zoom Rooms Dialog)
    Rectangle {
        anchors.centerIn: parent
        width: 340
        height: 200
        radius: 18
        color: BrandTheme.dialogTint
        border.color: BrandTheme.lineColor
        border.width: 1
        visible: root.activeModal === "end"
        z: 20

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 24
            spacing: 12

            Text {
                text: "Do you want to leave this meeting?"
                font.bold: true
                font.pixelSize: 16
                color: BrandTheme.text
                Layout.alignment: Qt.AlignHCenter
            }

            // End for all button
            Button {
                id: endAllBtn
                Layout.fillWidth: true
                implicitHeight: 42
                text: "End Meeting for All"
                contentItem: Text {
                    text: endAllBtn.text
                    color: BrandTheme.primaryText
                    font.bold: true
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                background: Rectangle {
                    radius: 10
                    color: BrandTheme.text
                }
                onClicked: {
                    root.activeModal = ""
                    room.endMeetingForAll()
                }
            }

            // Leave meeting button
            Button {
                id: leaveMeetingBtn
                Layout.fillWidth: true
                implicitHeight: 42
                text: "Leave Meeting"
                contentItem: Text {
                    text: leaveMeetingBtn.text
                    color: BrandTheme.text
                    font.bold: true
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                background: Rectangle {
                    radius: 10
                    color: BrandTheme.fieldTint
                }
                onClicked: {
                    root.activeModal = ""
                    room.leaveMeeting()
                }
            }

            // Cancel
            Button {
                Layout.fillWidth: true
                text: "Cancel"
                flat: true
                onClicked: root.activeModal = ""
            }
        }
    }
}
