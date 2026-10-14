import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "components"

Rectangle {
    id: root
    anchors.fill: parent
    color: "transparent"
    property bool wallpaperVisible: true
    property bool minimalChrome: false
    Image {
        anchors.fill: parent
        source: room.backgroundImage
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        visible: root.wallpaperVisible
    }
    Rectangle {
        anchors.fill: parent
        color: Qt.rgba(BrandTheme.primary.r, BrandTheme.primary.g, BrandTheme.primary.b, 0.25)
        visible: root.wallpaperVisible
    }
    property date now: new Date()
    Timer { interval: 1000; running: !room.inMeeting; repeat: true; onTriggered: root.now = new Date() }
    RowLayout {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 24
        visible: !room.inMeeting && !root.minimalChrome
        Text { Layout.fillWidth: true; text: room.roomName; color: BrandTheme.text; font.pixelSize: 22; font.bold: true; elide: Text.ElideRight }
        Text { text: "OPENROOM"; color: BrandTheme.textSecondary; font.pixelSize: 12; font.letterSpacing: 2 }
    }

    // Transparent lobby over the wallpaper; no fake events or meeting IDs.
    Rectangle {
        id: lobbyCard
        objectName: "lobbyCard"
        visible: !room.inMeeting
        anchors.centerIn: parent
        width: Math.min(900, parent.width - 48)
        height: root.width >= 700 ? 330 : 430
        radius: 24
        color: BrandTheme.panelTint
        border.color: BrandTheme.lineColor
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 28
            spacing: 12
            RowLayout {
                Layout.fillWidth: true
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Text { text: Qt.formatTime(root.now, "h:mm"); color: BrandTheme.text; font.pixelSize: 56; font.bold: true }
                    Text { text: Qt.formatDate(root.now, "dddd, MMMM d"); color: BrandTheme.textSecondary; font.pixelSize: 14 }
                }
                Rectangle {
                    implicitWidth: statusText.implicitWidth + 24
                    height: 30; radius: 15; color: BrandTheme.darkSlate
                    Text { id: statusText; anchors.centerIn: parent; text: room.zrcStatus; color: room.zrcStatus === "ERROR" ? BrandTheme.coralPink : BrandTheme.textSecondary; font.pixelSize: 11; font.bold: true }
                }
            }
            Text { Layout.fillWidth: true; text: "Your next meeting starts here."; color: BrandTheme.text; font.pixelSize: 21; font.bold: true; wrapMode: Text.WordWrap }
            Rectangle { Layout.fillWidth: true; height: 1; color: BrandTheme.borderSlate }
            GridLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                columns: root.width >= 700 ? 3 : 1
                columnSpacing: 12
                rowSpacing: 8
                Repeater {
                    model: [
                        { title: "Join a meeting", detail: "Enter the meeting ID and optional passcode using the keypad." },
                        { title: "Native meeting experience", detail: "Participant names and video appear here when you join." },
                        { title: "Live diagnostics", detail: "Open Backend logs above to see SDK activity." }
                    ]
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        implicitHeight: 70
                        radius: 14
                        color: BrandTheme.darkSlate
                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 12
                            spacing: 5
                            Text { Layout.fillWidth: true; text: modelData.title; color: BrandTheme.text; font.pixelSize: 14; font.bold: true; wrapMode: Text.WordWrap }
                            Text { Layout.fillWidth: true; Layout.fillHeight: true; text: modelData.detail; color: BrandTheme.textSecondary; font.pixelSize: 12; wrapMode: Text.WordWrap }
                        }
                    }
                }
            }
        }
    }
    Text {
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottomMargin: 20
        visible: !room.inMeeting && !root.minimalChrome
        text: room.backendMode + " / Native Qt endpoint"
        color: BrandTheme.textSecondary
        font.pixelSize: 12
    }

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
            visible: !root.minimalChrome
            height: visible ? 56 : 0
            color: BrandTheme.panelTint
            border.color: BrandTheme.lineColor

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 24
                anchors.rightMargin: 24
                spacing: 16

                Text { text: "🔒"; font.pixelSize: 16 }

                Text {
                    Layout.fillWidth: true
                    text: room.meetingTopic.length > 0 ? room.meetingTopic : "Zoom Conference"
                    color: BrandTheme.primaryText
                    font.pixelSize: 17
                    font.bold: true
                    elide: Text.ElideRight
                }

                Rectangle {
                    visible: root.width >= 800
                    width: 1
                    height: 20
                    color: BrandTheme.border
                }

                Text {
                    visible: root.width >= 800
                    text: "Meeting ID: " + room.meetingId
                    color: BrandTheme.primaryText
                    font.pixelSize: 14
                }

                Item { Layout.fillWidth: true }

                Text {
                    text: "👥 " + room.participantCount
                    color: BrandTheme.primaryText
                    font.pixelSize: 14
                    font.bold: true
                }

                Rectangle {
                    height: 32
                    width: 90
                    radius: 8
                    color: BrandTheme.fieldTint
                    border.color: BrandTheme.lineColor

                    RowLayout {
                        anchors.centerIn: parent
                        spacing: 6
                        Text { text: "⏱"; font.pixelSize: 12 }
                        Text {
                            text: Math.floor(room.meetingDuration / 60) + ":" + ((room.meetingDuration % 60 < 10 ? "0" : "") + (room.meetingDuration % 60))
                            color: BrandTheme.primaryText
                            font.pixelSize: 13
                            font.bold: true
                        }
                    }
                }
            }
        }

        Rectangle {
            id: participantVideoNotice
            objectName: "participantVideoNotice"
            anchors.top: meetingHeader.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: 16
            anchors.rightMargin: 16
            visible: room.participantVideoStatus.length > 0
            height: visible ? videoNoticeText.implicitHeight + 24 : 0
            radius: 8
            color: BrandTheme.dialogTint
            border.color: BrandTheme.lineColor

            Text {
                id: videoNoticeText
                objectName: "participantVideoNoticeText"
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.margins: 12
                text: room.participantVideoStatus
                wrapMode: Text.WordWrap
                color: BrandTheme.primaryText
                font.pixelSize: 14
            }
        }

        // Live participant gallery driven by the native Meeting SDK.
        GridView {
            id: participantGallery
            anchors.top: participantVideoNotice.bottom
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
                    color: BrandTheme.panelTint
                    border.color: modelData.talking ? BrandTheme.surface : BrandTheme.border
                    border.width: modelData.talking ? 3 : 1

                    Image {
                        id: participantVideo
                        objectName: "participantVideo-" + modelData.userId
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
                        color: BrandTheme.primaryText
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
                        color: BrandTheme.fieldTint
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
                                color: BrandTheme.primaryText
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
            color: BrandTheme.primaryText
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
}
