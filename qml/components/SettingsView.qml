import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ScrollView {
    id: root
    contentWidth: availableWidth
    contentHeight: form.height + 48
    clip: true
    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
    onVisibleChanged: { if (!visible) deviceDiagnostics.stopMicTest() }

    ColumnLayout {
        id: form
        width: Math.min(680, root.availableWidth - 40)
        x: (root.availableWidth - width) / 2
        y: 24
        spacing: 18
        Text { Layout.fillWidth: true; text: "Appliance settings"; color: BrandTheme.textPrimary; font.pixelSize: 26; font.bold: true; wrapMode: Text.WordWrap }
        Text { Layout.fillWidth: true; text: "Display preferences, window controls and local diagnostics."; color: BrandTheme.textSecondary; font.pixelSize: 13; wrapMode: Text.WordWrap }
        DeviceChecks { Layout.fillWidth: true }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: nameColumn.implicitHeight + 40
            radius: 18
            color: BrandTheme.cardBg
            border.color: BrandTheme.borderSlate
            ColumnLayout {
                id: nameColumn
                anchors.fill: parent
                anchors.margins: 20
                spacing: 12
                Text { text: "ROOM DISPLAY NAME"; color: BrandTheme.textSecondary; font.pixelSize: 11; font.bold: true; font.letterSpacing: 1 }
                TextField {
                    Layout.fillWidth: true
                    text: room.roomName
                    color: BrandTheme.textPrimary
                    font.pixelSize: 16
                    selectByMouse: true
                    onEditingFinished: room.setRoomName(text)
                    background: Rectangle { radius: 10; color: BrandTheme.deepNavy; border.color: parent.activeFocus ? BrandTheme.zoomBlue : BrandTheme.borderSlate }
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: displayColumn.implicitHeight + 40
            radius: 18
            color: BrandTheme.cardBg
            border.color: BrandTheme.borderSlate
            ColumnLayout {
                id: displayColumn
                anchors.fill: parent
                anchors.margins: 20
                spacing: 16
                Text { text: "MAIN DISPLAY"; color: BrandTheme.textSecondary; font.pixelSize: 11; font.bold: true; font.letterSpacing: 1 }
                RowLayout {
                    Layout.fillWidth: true
                    ColumnLayout {
                        Layout.fillWidth: true
                        Text { Layout.fillWidth: true; text: "Kiosk mode"; color: BrandTheme.textPrimary; font.pixelSize: 15; font.bold: true }
                        Text { Layout.fillWidth: true; text: "Hide window borders for dedicated conference hardware."; color: BrandTheme.textSecondary; font.pixelSize: 12; wrapMode: Text.WordWrap }
                    }
                    Switch { checked: room.kioskMode; onToggled: room.setKioskMode(checked) }
                }
                Rectangle { Layout.fillWidth: true; height: 1; color: BrandTheme.borderSlate }
                Text { Layout.fillWidth: true; text: "The keypad, participant video and meeting controls share this display."; color: BrandTheme.textSecondary; font.pixelSize: 12; wrapMode: Text.WordWrap }
                Button {
                    id: minimizeButton
                    text: "Minimize OpenRoom"
                    onClicked: room.minimizeWindow("main")
                    contentItem: Text { text: minimizeButton.text; color: BrandTheme.textPrimary; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    background: Rectangle { implicitWidth: 164; implicitHeight: 40; radius: 10; color: minimizeButton.hovered ? BrandTheme.borderSlate : BrandTheme.darkSlate }
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: audioColumn.implicitHeight + 40
            radius: 18
            color: BrandTheme.cardBg
            border.color: BrandTheme.borderSlate
            ColumnLayout {
                id: audioColumn
                anchors.fill: parent
                anchors.margins: 20
                spacing: 12
                Text { text: "AUDIO CHECK"; color: BrandTheme.textSecondary; font.pixelSize: 11; font.bold: true; font.letterSpacing: 1 }
                Text { Layout.fillWidth: true; text: "Play the appliance's test chime to check speaker output."; color: BrandTheme.textSecondary; font.pixelSize: 13; wrapMode: Text.WordWrap }
                Button {
                    id: speakerButton
                    text: "Play test chime"
                    onClicked: room.testSpeakerTone()
                    contentItem: Text { text: speakerButton.text; color: BrandTheme.primaryText; font.pixelSize: 13; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    background: Rectangle { implicitWidth: 152; implicitHeight: 42; radius: 10; color: BrandTheme.buttonTint }
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: networkColumn.implicitHeight + 40
            radius: 18
            color: BrandTheme.cardBg
            border.color: BrandTheme.borderSlate
            ColumnLayout {
                id: networkColumn
                anchors.fill: parent
                anchors.margins: 20
                spacing: 10
                Text { text: "LOCAL NETWORK & AV"; color: BrandTheme.textSecondary; font.pixelSize: 11; font.bold: true; font.letterSpacing: 1 }
                Text { Layout.fillWidth: true; text: "Appliance IP: " + room.ipAddress; color: BrandTheme.textPrimary; font.pixelSize: 13; wrapMode: Text.WrapAnywhere }
                Text { Layout.fillWidth: true; text: "ZR-CSAPI · TCP 2244 · Crestron / Extron"; color: BrandTheme.textSecondary; font.pixelSize: 13; wrapMode: Text.WordWrap }
                Text { Layout.fillWidth: true; text: "Pairing PIN: " + room.pairingPin; color: BrandTheme.textSecondary; font.pixelSize: 13; visible: room.pairingSupported }
                Text { Layout.fillWidth: true; text: "Local address information does not verify internet access. See Backend logs for connection activity."; color: BrandTheme.text; font.pixelSize: 12; wrapMode: Text.WordWrap }
            }
        }
    }
}
