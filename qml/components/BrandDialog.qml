import QtQuick
import QtQuick.Controls

Dialog {
    id: control
    padding: 20
    palette.window: BrandTheme.panelTint
    palette.windowText: BrandTheme.text
    palette.base: BrandTheme.fieldTint
    palette.text: BrandTheme.text
    palette.button: BrandTheme.fieldTint
    palette.buttonText: BrandTheme.text
    palette.highlight: BrandTheme.primary
    palette.highlightedText: BrandTheme.primaryText
    palette.light: BrandTheme.background
    palette.mid: BrandTheme.border
    palette.dark: BrandTheme.primary
    background: Rectangle {
        color: BrandTheme.dialogTint
        border.color: BrandTheme.lineColor
        radius: 18
    }
    header: Label {
        text: control.title
        visible: text.length > 0
        color: BrandTheme.text
        font.pixelSize: 18
        font.bold: true
        leftPadding: 20
        rightPadding: 20
        topPadding: 20
        bottomPadding: 12
        elide: Text.ElideRight
    }
}
