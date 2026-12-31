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
    property int bottomInset: 0
    property bool showNonVideoParticipants: true
    property bool hideSelfView: false
    property bool animateReactions: true
    signal joinRequested()
    signal setupRequested()
    readonly property var visibleParticipants: {
        var people = [], source = room.participants
        for(var i = 0; i < source.length; ++i) {
            if(hideSelfView && source[i].isSelf) continue
            if(!showNonVideoParticipants && !source[i].videoOn) continue
            people.push(source[i])
        }
        if(room.layoutMode === "speaker" && people.length > 1) {
            for(var j=0; j<people.length; ++j) if(people[j].talking) return [people[j]]
            return [people[0]]
        }
        return people
    }
    Image {
        anchors.fill: parent; source: room.backgroundImage
        fillMode: Image.PreserveAspectCrop; asynchronous: true
        visible: root.wallpaperVisible && !room.inMeeting
    }
    Rectangle { anchors.fill: parent; color: "#151519"; visible: room.inMeeting }
    LobbyView {
        anchors.fill: parent; visible: !room.inMeeting
        onJoinRequested: root.joinRequested()
        onSetupRequested: root.setupRequested()
    }
    Item {
        id: meetingStage
        anchors.fill: parent
        visible: room.inMeeting

        Item { id: meetingHeader; width: parent.width; height: 58 }
        ToolButton {
            id: infoButton; objectName: "meetingInfoButton"
            x: 20; y: 16; width: 32; height: 32
            Accessible.name: "Meeting information"
            contentItem: RoomIcon { kind: "info"; strokeColor: "#e6e6ec" }
            onClicked: infoPopup.open()
        }
        RoomIcon {
            anchors { right: parent.right; top: parent.top; margins: 22 }
            width: 24; height: 24; kind: "shield"
            strokeColor: room.meetingLocked ? "#38c766" : "#acadb6"
            Accessible.name: room.meetingLocked ? "Meeting locked" : "Meeting unlocked"
        }
        Popup {
            id: infoPopup; objectName: "meetingInfoPopup"
            x: 20; y: 58; width: Math.min(380, root.width - 40); padding: 22
            background: Rectangle { radius: 14; color: "#ef2c2c32" }
            contentItem: ColumnLayout {
                spacing: 16
                Text { Layout.fillWidth: true; text: room.meetingTopic.length ? room.meetingTopic : "Meeting information"; color: "white"; font.pixelSize: 18; font.bold: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText }
                Text { Layout.fillWidth: true; text: "Meeting ID   " + room.meetingId; color: "#dddde5"; font.pixelSize: 14; wrapMode: Text.WrapAnywhere; textFormat: Text.PlainText }
                Text { text: "Participants   " + room.participantCount; color: "#dddde5"; font.pixelSize: 14 }
                Text { text: "Duration   " + Math.floor(room.meetingDuration / 60) + " min"; color: "#dddde5"; font.pixelSize: 14 }
            }
        }
        Connections { target: room; function onInMeetingChanged() { if(!room.inMeeting) infoPopup.close() } }
        Rectangle {
            anchors { left: parent.left; bottom: parent.bottom; leftMargin: 12; bottomMargin: root.width < 1000 ? root.bottomInset + 12 : 12 }
            width: roomTag.implicitWidth + 10; height: 24; radius: 3; color: "#bb303037"
            Text { id: roomTag; anchors.centerIn: parent; text: room.roomName; color: "white"; font.pixelSize: 13; textFormat: Text.PlainText }
        }
        Rectangle {
            id: participantVideoNotice
            objectName: "participantVideoNotice"
            anchors.top: meetingHeader.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: 16
            anchors.rightMargin: 16
            visible: !room.rtmsVideoEnabled && room.participantVideoStatus.length > 0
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
        Loader {
            anchors.top: meetingHeader.bottom
            anchors.bottom: parent.bottom
            anchors.bottomMargin: root.bottomInset
            anchors.left: parent.left
            anchors.right: parent.right
            active: room.rtmsVideoEnabled && room.inMeeting
            sourceComponent: Component {
                RtmsVideoPane {
                    videoSource: room.rtmsVideoSource
                    onReconnectRequested: if (videoSource) videoSource.reconnect()
                }
            }
        }
        GridView {
            id: participantGallery
            objectName: "participantGallery"
            visible: !room.rtmsVideoEnabled
            anchors.top: participantVideoNotice.bottom
            anchors.bottom: parent.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.margins: 16
            anchors.bottomMargin: root.bottomInset + 8
            clip: true
            model: root.visibleParticipants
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
                    color: "#151519"
                    border.color: modelData.talking ? "#65cc83" : "#3a3a43"
                    border.width: participantGallery.count <= 1 ? 0 : modelData.talking ? 2 : 1

                    Image {
                        id: participantVideo
                        objectName: "participantVideo-" + modelData.userId
                        anchors.fill: parent
                        fillMode: Image.PreserveAspectCrop
                        asynchronous: true
                        cache: false
                        readonly property bool receivingVideo: modelData.videoOn && modelData.videoSubscribed !== false
                        visible: receivingVideo && status === Image.Ready

                        function refreshFrame() {
                            if (meetingStage.visible && receivingVideo) {
                                source = "image://meetingvideo/" + modelData.userId + "?frame=" + Date.now()
                            } else {
                                source = ""
                            }
                        }

                        Component.onCompleted: refreshFrame()
                        onReceivingVideoChanged: refreshFrame()

                        Timer {
                            interval: modelData.videoPollInterval || 120
                            repeat: true
                            running: meetingStage.visible && participantVideo.receivingVideo
                            onTriggered: participantVideo.refreshFrame()
                        }
                    }

                    RoomIcon {
                        anchors.centerIn: parent
                        width: Math.min(280, parent.width * 0.34, parent.height * 0.55)
                        height: width; kind: "videoOff"; strokeColor: "#eeeef1"
                        visible: !participantVideo.visible && !modelData.videoOn
                    }

                    Text {
                        anchors.centerIn: parent
                        text: "Video paused"
                        color: BrandTheme.primaryText
                        visible: modelData.videoOn && modelData.videoSubscribed === false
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

        RoomIcon {
            anchors.centerIn: parent
            width: Math.min(280, parent.width * 0.25); height: width
            visible: !room.rtmsVideoEnabled && participantGallery.count === 0
            kind: "videoOff"; strokeColor: "#eeeef1"
        }
    }

    ReactionOverlay {
        id: reactionOverlay
        z: 1
        x: Math.max(0, root.width - width - 24)
        y: Math.max(0, root.height - root.bottomInset - height - 24 - lift)
    }

    Connections {
        target: room
        function onInMeetingChanged() {
            if (!room.inMeeting)
                reactionOverlay.dismiss()
        }
        function onReactionReceived(emoji) {
            if (room.inMeeting && emoji.length)
                reactionOverlay.showEmoji(emoji, root.animateReactions)
        }
    }
}
