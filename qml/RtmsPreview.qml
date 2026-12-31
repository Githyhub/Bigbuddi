import QtQuick
import QtQuick.Controls
import "components"

ApplicationWindow {
    id: window
    width: 1024
    height: 680
    visible: true
    title: "Bigbuddi — RTMS native video"
    RtmsVideoPane {
        anchors.fill: parent
        videoSource: rtmsSource
        onReconnectRequested: rtmsSource.reconnect()
    }
}
