import QtQuick
import QtQuick.Controls

Button {
    id: root
    property bool menuStyle: false
    implicitWidth: Math.max(100, label.implicitWidth + 28)
    implicitHeight: 40
    padding: 10
    background: Rectangle {
        radius: 8
        color: root.menuStyle ? (root.hovered || root.down ? "#575760" : "transparent")
                             : root.down || root.hovered ? "#084bcc" : "#0b5cff"
        opacity: root.enabled ? 1 : 0.4
        border.color: root.visualFocus ? (root.menuStyle ? "white" : "#242429") : "transparent"
    }
    contentItem: Text {
        id: label
        text: root.text; color: root.enabled ? "white" : "#96969f"
        font: root.font; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
}
