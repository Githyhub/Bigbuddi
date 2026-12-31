import QtQuick
import QtQuick.Controls

Rectangle {
    id: root
    objectName: "rtmsVideoPane"
    property var videoSource
    signal reconnectRequested()
    color: "#10141f"
    Image {
        objectName: "rtmsVideoFrame"
        anchors.fill: parent
        anchors.margins: 12
        fillMode: Image.PreserveAspectFit
        cache: false
        visible: root.videoSource && root.videoSource.hasFrame
        source: visible ? "image://meetingvideo/1?frame=" + root.videoSource.frameRevision : ""
    }
    Label {
        anchors.centerIn: parent
        width: Math.min(620, parent.width - 48)
        text: root.videoSource ? root.videoSource.status : "RTMS is unavailable in this build."
        visible: !root.videoSource || !root.videoSource.hasFrame
        color: "white"
        font.pixelSize: 18
        wrapMode: Text.WordWrap
        horizontalAlignment: Text.AlignHCenter
    }
    Rectangle {
        anchors.bottom: parent.bottom
        width: parent.width
        height: 56
        color: "#cc10141f"
        Label {
            anchors.left: parent.left
            anchors.leftMargin: 16
            anchors.right: reconnect.left
            anchors.rightMargin: 16
            anchors.verticalCenter: parent.verticalCenter
            color: "white"
            text: root.videoSource ? root.videoSource.status : "RTMS"
            elide: Text.ElideRight
        }
        Button {
            id: reconnect
            anchors.right: parent.right
            anchors.rightMargin: 12
            anchors.verticalCenter: parent.verticalCenter
            text: "Reconnect video"
            onClicked: root.reconnectRequested()
        }
    }
}
