import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "components"

Control {
    background: Rectangle { color: BrandTheme.accent }
    palette.window: BrandTheme.accent
    palette.windowText: BrandTheme.primaryText
    palette.button: BrandTheme.primary
    palette.buttonText: BrandTheme.primaryText
    palette.text: BrandTheme.primaryText
    palette.highlight: BrandTheme.surface
    palette.highlightedText: BrandTheme.textMuted
    property bool followTail: true
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8
        RowLayout {
            Layout.fillWidth: true
            Label { text: "Backend Console"; color: BrandTheme.primaryText; font.bold: true; font.pixelSize: 18 }
            Item { Layout.fillWidth: true }
            CheckBox { text: "Follow tail"; checked: true; onToggled: { followTail = checked; if (checked) logList.positionViewAtEnd() } }
            Button { text: "Copy all"; onClicked: backendConsole.copyAll() }
            Button { text: "Clear view"; onClicked: backendConsole.clear() }
        }
        Label {
            Layout.fillWidth: true
            text: "Live app + SDK output • Select text to copy • Last 2,000 lines • Read-only"
            color: BrandTheme.primaryText
            wrapMode: Text.Wrap
        }
        ListView {
            id: logList
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 3
            model: backendConsole
            reuseItems: true
            ScrollBar.vertical: ScrollBar {}
            delegate: TextEdit {
                required property string logLine
                required property string logColor
                width: logList.width - 14
                text: logLine
                color: logColor
                font.family: "monospace"
                font.pixelSize: 13
                textFormat: TextEdit.PlainText
                wrapMode: TextEdit.WrapAnywhere
                readOnly: true
                selectByMouse: true
                selectionColor: BrandTheme.surface
                selectedTextColor: BrandTheme.textMuted
            }
            onCountChanged: if (followTail) Qt.callLater(positionViewAtEnd)
        }
        Label {
            Layout.fillWidth: true
            text: "Log: " + backendConsole.logPath + " • Reopen: Ctrl+Shift+L or Backend logs"
            color: BrandTheme.primaryText
            elide: Text.ElideMiddle
        }
    }
}
