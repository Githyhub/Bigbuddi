import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    property date now: new Date()
    property string feedback: ""
    signal joinRequested()
    signal setupRequested()
    Timer { interval: 1000; repeat: true; running: root.visible; onTriggered: root.now = new Date() }
    Timer { id: feedbackTimer; interval: 5000; onTriggered: root.feedback = "" }
    Text {
        anchors { left: parent.left; top: parent.top; margins: 26 }
        width: parent.width / 2; text: room.roomName; color: "white"
        font.pixelSize: 14; elide: Text.ElideRight
    }
    Text {
        anchors { right: parent.right; top: parent.top; margins: 26 }
        text: room.pairingSupported ? "Pairing code  " + room.pairingPin : ""
        visible: room.pairingSupported && room.pairingPin.length > 0
        color: "white"; font.pixelSize: 14
    }
    Rectangle {
        id: card
        objectName: "lobbyCard"
        anchors.centerIn: parent
        width: Math.min(1080, parent.width * (parent.width < 700 ? 0.9 : 0.62))
        height: Math.min(500, parent.height * (parent.width < 700 ? 0.68 : 0.55))
        radius: 22; color: "#b31b2238"; clip: true
        readonly property bool stacked: root.width < 700
        Rectangle {
            width: card.stacked ? parent.width : parent.width / 2
            height: card.stacked ? parent.height * 0.48 : parent.height
            radius: 22; color: "#fafafa"
            Rectangle {
                anchors.right: parent.right; width: 22; height: parent.height
                color: parent.color; visible: !card.stacked
            }
            Rectangle {
                anchors.bottom: parent.bottom; height: 22; width: parent.width
                color: parent.color; visible: card.stacked
            }
            ColumnLayout {
                anchors.centerIn: parent; width: parent.width - 40; spacing: 12
                Row {
                    Layout.alignment: Qt.AlignHCenter; spacing: 3
                    Text { id: clockText; text: Qt.formatTime(root.now,"h:mm AP").split(" ")[0]; color: "#23232a"; font.pixelSize: card.stacked ? 38 : 48 }
                    Text { text: Qt.formatTime(root.now,"AP"); color: "#46464f"; font.pixelSize: 25; anchors.baseline: clockText.baseline }
                }
                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: Qt.formatDate(root.now,"dddd, MMMM d")
                    color: "#777780"; font.pixelSize: 15
                }
                Button {
                    id: signIn; objectName: "lobbySignInButton"
                    Layout.alignment: Qt.AlignHCenter
                    implicitWidth: 180; implicitHeight: 42
                    text: room.oauthAuthorized ? "Account settings" : "Sign in"
                    onClicked: root.setupRequested()
                    contentItem: Text { text: signIn.text; color: "white"; font.pixelSize: 15; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    background: Rectangle { radius: 10; color: signIn.down || signIn.hovered ? "#084bcc" : "#0b5cff"; border.color: signIn.visualFocus ? "#24242b" : "transparent" }
                }
            }
        }
        Item {
            x: card.stacked ? 0 : parent.width / 2
            y: card.stacked ? parent.height * 0.48 : 0
            width: card.stacked ? parent.width : parent.width / 2
            height: card.stacked ? parent.height * 0.52 : parent.height
            RowLayout {
                anchors.centerIn: parent; width: Math.min(280, parent.width - (card.stacked ? 26 : 40)); spacing: 16
                Repeater {
                    model: [ { label: "Meet now", icon: "video", color: "#ff742e", action: "meet" },
                             { label: "Join", icon: "join", color: "#0b5cff", action: "join" } ]
                    Button {
                        id: tile
                        objectName: "lobby" + modelData.action + "Button"
                        Layout.fillWidth: true; Layout.preferredWidth: 1
                        implicitHeight: Math.min(128, parent.width / 3 + 30)
                        padding: 0
                        Accessible.name: modelData.label
                        onClicked: {
                            if(modelData.action === "join") root.joinRequested()
                            else if (!room.startInstantMeeting()) {
                                root.feedback = "Unable to start a meeting. Check account settings."
                                feedbackTimer.restart()
                            }
                        }
                        background: Item { }
                        contentItem: Column {
                            spacing: 10
                            Rectangle {
                                anchors.horizontalCenter: parent.horizontalCenter
                                width: Math.min(88, tile.width - 4); height: width; radius: 20
                                color: tile.hovered || tile.down ? Qt.lighter(modelData.color,1.15) : modelData.color
                                border.width: tile.visualFocus ? 2 : 0; border.color: "white"
                                RoomIcon { anchors.centerIn: parent; width: parent.width * 0.54; height: width; kind: modelData.icon }
                            }
                            Text { width: parent.width; text: modelData.label; color: "white"; font.pixelSize: 13; horizontalAlignment: Text.AlignHCenter; elide: Text.ElideRight }
                        }
                    }
                }
            }
        }
    }
    Rectangle {
        anchors.centerIn: parent; z: 5; width: Math.min(root.width - 40, feedbackText.implicitWidth + 40)
        height: feedbackText.implicitHeight + 24; radius: 10; color: "#e62b2b32"
        visible: root.feedback.length > 0
        Text { id: feedbackText; anchors.fill: parent; anchors.margins: 12; text: root.feedback; color: "white"; wrapMode: Text.WordWrap; horizontalAlignment: Text.AlignHCenter }
    }
    Text {
        objectName: "lobbyWordmark"
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 24 }
        text: "Bigbuddi"; color: "white"; font.pixelSize: root.height < 600 ? 28 : 42; font.letterSpacing: -1
    }
}
