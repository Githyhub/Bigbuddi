import QtQuick

Rectangle {
    id: reaction
    objectName: "meetingReactionOverlay"
    property string emoji
    property real lift: 0
    width: 76
    height: width
    radius: width / 2
    color: "#36363c"
    border.color: "#666670"
    visible: lifetime.running

    function showEmoji(value, animate) {
        motion.stop()
        emoji = value
        lift = 0
        opacity = 1
        lifetime.restart()
        if (animate)
            motion.start()
    }

    function dismiss() {
        motion.stop()
        lifetime.stop()
    }

    Text {
        anchors.centerIn: parent
        text: reaction.emoji
        color: "#ffdd72"
        font.family: BrandTheme.emojiFontFamily
        font.pixelSize: 42
        textFormat: Text.PlainText
    }

    Timer { id: lifetime; interval: 2000 }
    ParallelAnimation {
        id: motion
        NumberAnimation { target: reaction; property: "lift"; to: 140; duration: 2000; easing.type: Easing.OutCubic }
        SequentialAnimation {
            PauseAnimation { duration: 1100 }
            NumberAnimation { target: reaction; property: "opacity"; to: 0; duration: 900 }
        }
    }
}
