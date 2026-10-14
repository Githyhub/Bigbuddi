import QtQuick
import QtQuick.Controls

Button {
    id: control
    implicitWidth: Math.max(120, contentItem.implicitWidth + 32)
    implicitHeight: 44
    contentItem: Text {
        text: control.text
        font: control.font
        color: BrandTheme.primaryText
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    background: Rectangle {
        radius: 10
        color: control.down || control.hovered ? BrandTheme.hoverTint : BrandTheme.buttonTint
        border.color: BrandTheme.lineColor
        opacity: control.enabled ? 1 : 0.55
    }
}
