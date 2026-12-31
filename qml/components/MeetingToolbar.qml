import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    color: "#e636363e"
    radius: 14
    implicitHeight: 76
    property real windowHeight: 720
    property bool showNonVideoParticipants: true
    property bool hideSelfView: false
    property bool animateReactions: true
    signal endRequested()
    signal moreRequested()
    signal settingsRequested()
    function requestScreenShare() {
        if (room.screenSharing)
            room.toggleScreenShare()
        else
            shareDialog.open()
    }
    function openPopover(which) {
        moreMenu.close(); viewMenu.close(); reactMenu.close()
        if(which === "more") moreMenu.open()
        else if(which === "view") viewMenu.open()
        else reactMenu.open()
    }
    Connections {
        target: room
        function onInMeetingChanged() {
            if (!room.inMeeting) {
                chatDialog.close(); participantsDialog.close(); hostDialog.close()
                shareDialog.close(); moreMenu.close(); viewMenu.close(); reactMenu.close()
                chatInput.clear()
            }
        }
    }
    RowLayout {
        anchors.fill: parent; anchors.margins: 4; spacing: 0
        MeetingToolButton {
            objectName: "toolbarAudioButton"
            Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.minimumWidth: 0; Layout.fillHeight: true
            text: "Audio"; iconKind: "audio"; slashed: room.audioMuted
            description: room.audioMuted ? "Unmute microphone" : "Mute microphone"
            onClicked: room.toggleAudio()
        }
        MeetingToolButton {
            objectName: "toolbarVideoButton"
            Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.minimumWidth: 0; Layout.fillHeight: true
            text: "Video"; iconKind: "video"; slashed: room.videoMuted
            description: room.videoMuted ? "Start video" : "Stop video"
            onClicked: room.toggleVideo()
        }
        Rectangle { width: 1; height: 40; color: "#777780" }
        MeetingToolButton {
            objectName: "toolbarShareButton"
            Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.minimumWidth: 0; Layout.fillHeight: true
            text: room.screenSharing ? "Stop share" : "Share"; iconKind: "share"
            onClicked: root.requestScreenShare()
        }
        MeetingToolButton {
            objectName: "toolbarViewButton"
            Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.minimumWidth: 0; Layout.fillHeight: true
            text: "View"; iconKind: "view"; onClicked: root.openPopover("view")
        }
        MeetingToolButton {
            objectName: "toolbarReactButton"
            Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.minimumWidth: 0; Layout.fillHeight: true
            text: "React"; iconKind: "react"; onClicked: root.openPopover("react")
        }
        MeetingToolButton {
            objectName: "toolbarMoreButton"
            Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.minimumWidth: 0; Layout.fillHeight: true
            text: "More"; iconKind: "more"; onClicked: root.openPopover("more")
        }
        Item {
            Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.minimumWidth: 0; Layout.fillHeight: true
            MeetingToolButton {
                objectName: "toolbarEndButton"
                anchors.fill: parent
                anchors.leftMargin: 6
                anchors.rightMargin: 3
                anchors.topMargin: 4
                anchors.bottomMargin: 4
                text: "Leave"; iconKind: "end"; danger: true; description: "Leave meeting"
                onClicked: root.endRequested()
            }
        }
    }
    Popup {
        id: moreMenu; objectName: "toolbarMorePopup"
        x: Math.max(0, root.width - width - 10); y: -height - 10
        width: Math.min(350, root.width); padding: 14
        background: Rectangle { color: "#f238383f"; radius: 14; border.color: "#44444c" }
        contentItem: ColumnLayout {
            spacing: 10
            GridLayout {
                Layout.fillWidth: true; columns: 3; columnSpacing: 4; rowSpacing: 4
                MeetingToolButton { Layout.fillWidth: true; implicitWidth: 96; text: "Camera mode"; iconKind: "video"; onClicked: { moreMenu.close(); root.moreRequested() } }
                MeetingToolButton { Layout.fillWidth: true; implicitWidth: 96; text: "Switch camera"; iconKind: "video"; enabled: false; description: "Use camera settings to choose a camera" }
                MeetingToolButton { objectName: "toolbarParticipantsButton"; Layout.fillWidth: true; implicitWidth: 96; text: "Participants"; iconKind: "participants"; badge: room.participantCount.toString(); onClicked: { moreMenu.close(); participantsDialog.open() } }
                MeetingToolButton { objectName: "toolbarChatButton"; Layout.fillWidth: true; implicitWidth: 96; text: "Chat"; iconKind: "chat"; onClicked: { moreMenu.close(); chatDialog.open() } }
                MeetingToolButton { Layout.fillWidth: true; implicitWidth: 96; text: "Captions"; iconKind: "captions"; enabled: false; description: "Captions are not available with this backend" }
                MeetingToolButton { objectName: "toolbarSettingsButton"; Layout.fillWidth: true; implicitWidth: 96; text: "Settings"; iconKind: "settings"; onClicked: { moreMenu.close(); root.settingsRequested() } }
            }
            Rectangle { Layout.fillWidth: true; height: 1; color: "#62626b" }
            RowLayout {
                Layout.fillWidth: true
                RoomActionButton { objectName: "toolbarHostButton"; text: "Host tools"; menuStyle: true; onClicked: { moreMenu.close(); hostDialog.open() } }
                Item { Layout.fillWidth: true }
                RoomActionButton { text: "Backend logs"; menuStyle: true; onClicked: { moreMenu.close(); backendConsole.showWindow() } }
            }
            RowLayout {
                Layout.fillWidth: true
                RoomIcon { width: 20; height: 20; kind: "speaker" }
                Slider { objectName: "toolbarSpeakerVolume"; Layout.fillWidth: true; from: 0; to: 100; value: room.speakerVolume; onMoved: room.setSpeakerVolume(Math.round(value)) }
            }
        }
    }
    Popup {
        id: viewMenu; objectName: "toolbarViewPopup"
        x: Math.max(0, (root.width - width) / 2); y: -height - 10
        width: Math.min(340, root.width); padding: 18
        background: Rectangle { color: "#f238383f"; radius: 14; border.color: "#44444c" }
        contentItem: ColumnLayout {
            spacing: 14
            Text { Layout.alignment: Qt.AlignHCenter; text: "View"; color: "white"; font.pixelSize: 16; font.bold: true }
            Text { text: "Primary display"; color: "#ddddE5"; font.pixelSize: 13 }
            RowLayout {
                Layout.fillWidth: true
                Button { objectName: "toolbarGalleryButton"; Layout.fillWidth: true; text: "Gallery"; highlighted: room.layoutMode === "gallery"; onClicked: room.setLayoutMode("gallery") }
                Button { objectName: "toolbarSpeakerButton"; Layout.fillWidth: true; text: "Speaker"; highlighted: room.layoutMode === "speaker"; onClicked: room.setLayoutMode("speaker") }
            }
            CheckBox { objectName: "toolbarNonVideoToggle"; text: "Show non-video participants"; palette.windowText: "white"; checked: root.showNonVideoParticipants; onToggled: root.showNonVideoParticipants = checked }
            CheckBox { objectName: "toolbarSelfViewToggle"; text: "Hide self view"; palette.windowText: "white"; checked: root.hideSelfView; onToggled: root.hideSelfView = checked }
        }
    }
    Popup {
        id: reactMenu; objectName: "toolbarReactPopup"
        x: Math.max(0, root.width - width - 10); y: -height - 10
        width: Math.min(350, root.width); padding: 16
        background: Rectangle { color: "#f238383f"; radius: 14; border.color: "#44444c" }
        contentItem: ColumnLayout {
            spacing: 10
            Text { text: "Reactions on this display"; color: "#dddde5"; font.pixelSize: 12 }
            RowLayout {
                Layout.fillWidth: true
                Repeater {
                    model: ["👏", "👍", "😂", "😮", "❤️", "🎉"]
                    Button {
                        objectName: "toolbarReaction-" + index
                        Layout.fillWidth: true; Layout.preferredWidth: 1; implicitWidth: 40
                        text: modelData; font.pixelSize: 23; flat: true
                        contentItem: Text { text: modelData; color: "#ffcd49"; font.pixelSize: 23; font.family: BrandTheme.emojiFontFamily; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        Accessible.name: "Show reaction " + modelData
                        onClicked: { room.sendReaction(modelData); reactMenu.close() }
                    }
                }
            }
            Rectangle { Layout.fillWidth: true; height: 1; color: "#62626b" }
            RowLayout {
                Layout.fillWidth: true
                Repeater {
                    model: [ {label:"Yes",emoji:"✅"}, {label:"No",emoji:"❌"}, {label:"Slower",emoji:"⏪"}, {label:"Faster",emoji:"⏩"}, {label:"Away",emoji:"☕"} ]
                    Button {
                        Layout.fillWidth: true; Layout.preferredWidth: 1; implicitWidth: 48
                        text: modelData.emoji + "\n" + modelData.label; flat: true
                        contentItem: Column {
                            spacing: 4
                            Text { width: parent.width; text: modelData.emoji; color: "#ffcd49"; font.family: BrandTheme.emojiFontFamily; font.pixelSize: 20; horizontalAlignment: Text.AlignHCenter }
                            Text { width: parent.width; text: modelData.label; color: "white"; font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter }
                        }
                        onClicked: { room.sendReaction(modelData.emoji); reactMenu.close() }
                    }
                }
            }
            Switch { objectName: "toolbarAnimateToggle"; text: "Animate emojis"; palette.windowText: "white"; checked: root.animateReactions; onToggled: root.animateReactions = checked }
        }
    }
    Rectangle {
        anchors.bottom: parent.top
        width: parent.width
        height: visible ? toolErrorText.implicitHeight + 20 : 0
        visible: room.meetingToolError.length > 0
        color: "#522334"
        RowLayout {
            anchors.fill: parent; anchors.margins: 10
            Text { id: toolErrorText; Layout.fillWidth: true; text: room.meetingToolError; textFormat: Text.PlainText; wrapMode: Text.WordWrap; color: "white" }
            ToolButton { text: "✕"; palette.buttonText: "white"; onClicked: room.clearMeetingToolError() }
        }
    }

    BrandDialog {
        id: shareDialog; objectName: "toolbarShareDialog"
        parent: Overlay.overlay; anchors.centerIn: parent
        title: "Share this screen?"; modal: true
        width: Math.min(440, root.width - 32); height: Math.min(280, root.windowHeight - 32)
        standardButtons: Dialog.Cancel
        contentItem: ColumnLayout {
            Label { Layout.fillWidth: true; text: "Everyone in the meeting will see the Jetson's entire primary display, including other windows you open."; wrapMode: Text.WordWrap }
            BrandButton { objectName: "toolbarStartShareButton"; text: "Share screen"; Layout.fillWidth: true; onClicked: { room.toggleScreenShare(); shareDialog.close() } }
        }
    }
    BrandDialog {
        id: hostDialog; objectName: "toolbarHostDialog"
        parent: Overlay.overlay; anchors.centerIn: parent
        title: "Host tools"; modal: true; standardButtons: Dialog.Close
        width: Math.min(400, root.width - 32); height: Math.min(360, root.windowHeight - 32)
        contentItem: ColumnLayout {
            spacing: 12
            Label { Layout.fillWidth: true; visible: !room.hostToolsAvailable; text: "Host or co-host access is required."; wrapMode: Text.WordWrap }
            BrandButton { objectName: "toolbarLockButton"; Layout.fillWidth: true; text: room.meetingLocked ? "Unlock meeting" : "Lock meeting"; enabled: room.hostToolsAvailable; onClicked: room.toggleMeetingLock() }
            BrandButton { objectName: "toolbarWaitingButton"; Layout.fillWidth: true; text: room.waitingRoomEnabled ? "Disable waiting room" : "Enable waiting room"; enabled: room.hostToolsAvailable; onClicked: room.toggleWaitingRoom() }
            BrandButton { Layout.fillWidth: true; text: "Mute all participants"; enabled: room.hostToolsAvailable; onClicked: room.muteAllParticipants() }
        }
    }
    BrandDialog {
        id: participantsDialog; objectName: "toolbarParticipantsDialog"
        parent: Overlay.overlay
        x: parent ? parent.width - width - 16 : 0; y: 16
        width: Math.min(400, root.width - 32); height: Math.max(220, root.windowHeight - root.height - 32)
        title: "Participants (" + room.participantCount + ")"; standardButtons: Dialog.Close
        contentItem: ColumnLayout {
            ListView {
                Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                model: room.participants; spacing: 6
                delegate: RowLayout {
                    width: ListView.view.width; height: 52
                    Label { Layout.fillWidth: true; text: modelData.name + (modelData.isSelf ? " (You)" : "") + (modelData.role.length ? " · " + modelData.role : ""); textFormat: Text.PlainText; elide: Text.ElideRight }
                    Label { text: modelData.micOn ? "Mic on" : "Muted"; font.pixelSize: 11 }
                }
            }
            BrandButton { Layout.fillWidth: true; text: "Mute all participants"; visible: room.hostToolsAvailable; onClicked: room.muteAllParticipants() }
        }
    }
    BrandDialog {
        id: chatDialog; objectName: "toolbarChatDialog"
        parent: Overlay.overlay
        x: parent ? parent.width - width - 16 : 0; y: 16
        width: Math.min(420, root.width - 32); height: Math.max(260, root.windowHeight - root.height - 32)
        title: "Meeting chat"; standardButtons: Dialog.Close
        contentItem: ColumnLayout {
            spacing: 10
            ListView {
                id: chatList
                Layout.fillWidth: true; Layout.fillHeight: true; clip: true; spacing: 12
                model: room.chatMessages
                onCountChanged: positionViewAtEnd()
                delegate: ColumnLayout {
                    width: ListView.view.width; spacing: 4
                    Label { Layout.fillWidth: true; text: modelData.sender + (modelData.privateMessage ? " · Private" : " · Everyone") + " · " + modelData.time; textFormat: Text.PlainText; wrapMode: Text.WordWrap; font.bold: true; font.pixelSize: 12 }
                    Label { Layout.fillWidth: true; text: modelData.text; textFormat: Text.PlainText; wrapMode: Text.WrapAnywhere }
                }
                Label { anchors.centerIn: parent; visible: chatList.count === 0; text: "No messages yet" }
            }
            Label { text: "To: Everyone"; font.bold: true; font.pixelSize: 12 }
            ScrollView {
                Layout.fillWidth: true; Layout.preferredHeight: 96
                TextArea { id: chatInput; objectName: "toolbarChatInput"; placeholderText: "Message everyone…"; wrapMode: TextEdit.Wrap; textFormat: TextEdit.PlainText; selectByMouse: true }
            }
            BrandButton {
                objectName: "toolbarSendChatButton"; Layout.fillWidth: true; text: "Send to everyone"
                enabled: chatInput.text.trim().length > 0 && chatInput.text.length <= 4096
                onClicked: { if (room.sendChatMessage(chatInput.text)) chatInput.clear() }
            }
        }
    }
}
