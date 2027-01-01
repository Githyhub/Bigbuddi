import QtQuick
import QtQuick.Controls

Button {
    id: control
    property string iconKind: "more"
    property bool slashed: false
    property bool danger: false
    property string badge: ""
    property string description: text
    implicitWidth: 100
    implicitHeight: 80
    padding: 4
    focusPolicy: Qt.StrongFocus
    Accessible.name: description
    ToolTip.visible: hovered
    ToolTip.text: description
    background: Rectangle {
        radius: control.danger ? 11 : 8
        color: control.danger ? (control.down ? "#8c2438" : control.hovered ? "#c33852" : "#ab2b44")
                              : control.down ? "#303030" : control.hovered || control.activeFocus ? "#202020" : "transparent"
        border.color: control.visualFocus ? "white" : control.danger ? "#e97085" : "transparent"
    }
    contentItem: Item {
        RoomIcon {
            id: icon
            width: 27; height: 27
            anchors.horizontalCenter: parent.horizontalCenter
            y: 6; kind: control.iconKind; slashed: control.slashed
            strokeColor: control.danger ? "white" : "#f7f7fa"
            opacity: control.enabled ? 1 : 0.35
        }
        Text {
            anchors.left: icon.right; anchors.top: icon.top
            text: control.badge; color: "white"; font.pixelSize: 12
        }
        Text {
            anchors.bottom: parent.bottom; anchors.bottomMargin: 4
            anchors.horizontalCenter: parent.horizontalCenter
            text: control.text; color: control.enabled ? "white" : "#777780"
            font.pixelSize: 11
            font.weight: control.danger ? Font.DemiBold : Font.Normal
        }
    }
}
