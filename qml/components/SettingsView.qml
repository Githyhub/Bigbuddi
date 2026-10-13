import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ScrollView {
    id: root
    contentWidth: availableWidth

    ColumnLayout {
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.min(680, parent.width - 48)
        spacing: 24

        // Title
        RowLayout {
            spacing: 12
            Rectangle {
                width: 44
                height: 44
                radius: 12
                color: BrandTheme.cardBg
                border.color: BrandTheme.borderSlate
                Text { anchors.centerIn: parent; text: "⚙️"; font.pixelSize: 20 }
            }
            ColumnLayout {
                Text {
                    text: "Room Appliance Settings & Diagnostics"
                    color: BrandTheme.textPrimary
                    font.pixelSize: 22
                    font.bold: true
                }
                Text {
                    text: "Configure dual-screen presentation, window minimization, and audio diagnostics"
                    color: BrandTheme.textSecondary
                    font.pixelSize: 12
                }
            }
        }

        // 1. Room Name Setting Card
        Rectangle {
            Layout.fillWidth: true
            height: 90
            radius: 16
            color: BrandTheme.cardBg
            border.color: BrandTheme.borderSlate
            border.width: 1

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 16
                spacing: 8

                Text {
                    text: "ROOM DISPLAY NAME"
                    color: BrandTheme.textSecondary
                    font.pixelSize: 11
                    font.bold: true
                }

                TextInput {
                    id: nameInput
                    Layout.fillWidth: true
                    text: room.roomName
                    color: BrandTheme.textPrimary
                    font.pixelSize: 16
                    font.bold: true
                    onEditingFinished: room.setRoomName(text)
                }
            }
        }

        // 2. JWT Authentication Option Card
        Rectangle {
            Layout.fillWidth: true
            height: 175
            radius: 16
            color: BrandTheme.cardBg
            border.color: BrandTheme.borderSlate
            border.width: 1

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 18
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        text: "ZOOM JWT AUTHENTICATION"
                        color: BrandTheme.textSecondary
                        font.pixelSize: 11
                        font.bold: true
                    }
                    Item { Layout.fillWidth: true }
                    Text {
                        text: room.hasJwtToken ? "🟢 " + (room.jwtStatus.length > 0 ? room.jwtStatus : "Authenticated") : "⚪ Not Configured"
                        color: room.hasJwtToken ? BrandTheme.emeraldGreen : BrandTheme.textMuted
                        font.pixelSize: 11
                        font.bold: true
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    height: 48
                    radius: 10
                    color: BrandTheme.midnightBlue
                    border.color: BrandTheme.borderSlate

                    TextInput {
                        id: jwtSettingInput
                        anchors.fill: parent
                        anchors.margins: 12
                        text: room.jwtToken
                        color: BrandTheme.textPrimary
                        font.pixelSize: 13
                        font.family: "Monospace, monospace"
                        selectByMouse: true
                        clip: true

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: "Paste Zoom JWT token (eyJhbGciOiJIUzI1Ni...)"
                            color: BrandTheme.textMuted
                            visible: jwtSettingInput.text.length === 0
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Button {
                        Layout.fillWidth: true
                        implicitHeight: 38
                        text: "Apply JWT Token 🚀"
                        font.bold: true
                        font.pixelSize: 12
                        enabled: jwtSettingInput.text.trim().length > 0

                        contentItem: Text {
                            text: parent.text
                            font: parent.font
                            color: parent.enabled ? "#FFFFFF" : BrandTheme.textMuted
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }

                        background: Rectangle {
                            radius: 8
                            color: parent.enabled ? BrandTheme.zoomBlue : BrandTheme.darkSlate
                        }

                        onClicked: room.authenticateWithJwt(jwtSettingInput.text.trim())
                    }

                    Button {
                        implicitWidth: 90
                        implicitHeight: 38
                        text: "Clear"
                        font.bold: true
                        font.pixelSize: 12

                        contentItem: Text {
                            text: parent.text
                            color: BrandTheme.coralPink
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }

                        background: Rectangle {
                            radius: 8
                            color: Qt.rgba(251/255, 50/255, 126/255, 0.12)
                            border.color: BrandTheme.coralPink
                        }

                        onClicked: {
                            jwtSettingInput.text = ""
                            room.clearJwtToken()
                        }
                    }
                }
            }
        }

        // 3. Dual-Display & Window Management Card
        Rectangle {
            Layout.fillWidth: true
            height: 280
            radius: 18
            color: BrandTheme.cardBg
            border.color: BrandTheme.borderSlate
            border.width: 1

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 20
                spacing: 16

                Text {
                    text: "DISPLAY & WINDOW CONTROLS"
                    color: BrandTheme.textSecondary
                    font.pixelSize: 11
                    font.bold: true
                }

                // Appliance Kiosk Toggle
                RowLayout {
                    Layout.fillWidth: true
                    ColumnLayout {
                        Text {
                            text: "Appliance Kiosk Mode (Get Rid of Windows)"
                            color: BrandTheme.textPrimary
                            font.pixelSize: 14
                            font.bold: true
                        }
                        Text {
                            text: "Removes window borders and titlebars for dedicated conference hardware"
                            color: BrandTheme.textSecondary
                            font.pixelSize: 12
                        }
                    }
                    Item { Layout.fillWidth: true }
                    Switch {
                        checked: room.kioskMode
                        onToggled: room.setKioskMode(checked)
                    }
                }

                Rectangle { Layout.fillWidth: true; height: 1; color: BrandTheme.borderSlate }

                // Quick Window Minimize Actions
                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        text: "Quick Window Minimization:"
                        color: BrandTheme.textSecondary
                        font.pixelSize: 13
                        font.bold: true
                    }
                    Item { Layout.fillWidth: true }
                    Button {
                        text: "Minimize TV"
                        background: Rectangle { radius: 8; color: BrandTheme.darkSlate; border.color: BrandTheme.borderSlate }
                        contentItem: Text { text: parent.text; color: BrandTheme.textPrimary; font.bold: true; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        onClicked: room.minimizeWindow("tv")
                    }
                    Button {
                        text: "Minimize Controller"
                        background: Rectangle { radius: 8; color: BrandTheme.darkSlate; border.color: BrandTheme.borderSlate }
                        contentItem: Text { text: parent.text; color: BrandTheme.textPrimary; font.bold: true; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        onClicked: room.minimizeWindow("monitor")
                    }
                    Button {
                        text: "Minimize Both"
                        background: Rectangle { radius: 8; color: Qt.rgba(251/255, 50/255, 126/255, 0.2); border.color: BrandTheme.coralPink }
                        contentItem: Text { text: parent.text; color: BrandTheme.coralPink; font.bold: true; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        onClicked: room.minimizeWindow("both")
                    }
                }

                Rectangle { Layout.fillWidth: true; height: 1; color: BrandTheme.borderSlate }

                // Screen Visibility Toggles
                RowLayout {
                    Layout.fillWidth: true
                    Text { text: "Screen 1 (TV Video Wall)"; color: BrandTheme.textPrimary; font.pixelSize: 13; font.bold: true }
                    Item { Layout.fillWidth: true }
                    Button {
                        text: room.tvWindowVisible ? "Window Visible" : "Window Hidden"
                        background: Rectangle { radius: 8; color: room.tvWindowVisible ? BrandTheme.zoomBlue : BrandTheme.darkSlate }
                        contentItem: Text { text: parent.text; color: "#FFFFFF"; font.bold: true; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        onClicked: room.setTvWindowVisible(!room.tvWindowVisible)
                    }
                }
            }
        }

        // 3. Audio Diagnostics Card
        Rectangle {
            Layout.fillWidth: true
            height: 180
            radius: 18
            color: BrandTheme.cardBg
            border.color: BrandTheme.borderSlate
            border.width: 1

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 20
                spacing: 16

                Text {
                    text: "AUDIO CHECKUP & HARDWARE DIAGNOSTICS"
                    color: BrandTheme.textSecondary
                    font.pixelSize: 11
                    font.bold: true
                }

                // Mic Level Meter
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    RowLayout {
                        Layout.fillWidth: true
                        Text { text: "Microphone Input Level"; color: BrandTheme.textPrimary; font.pixelSize: 13 }
                        Item { Layout.fillWidth: true }
                        Text { text: room.micLevel + "%"; color: BrandTheme.emeraldGreen; font.bold: true; font.pixelSize: 13 }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        height: 12
                        radius: 6
                        color: BrandTheme.midnightBlue
                        border.color: BrandTheme.borderSlate

                        Rectangle {
                            height: parent.height
                            radius: 6
                            width: parent.width * (room.micLevel / 100.0)
                            color: room.micLevel > 80 ? BrandTheme.coralPink : (room.micLevel > 50 ? BrandTheme.amber : BrandTheme.emeraldGreen)
                        }
                    }
                }

                // Speaker Test Button
                RowLayout {
                    Layout.fillWidth: true
                    Text { text: "TV / Soundbar Speaker Test"; color: BrandTheme.textPrimary; font.pixelSize: 13 }
                    Item { Layout.fillWidth: true }
                    Button {
                        text: "▶ Play Test Chime"
                        background: Rectangle { radius: 8; color: Qt.rgba(11/255, 92/255, 255/255, 0.2); border.color: BrandTheme.zoomBlue }
                        contentItem: Text { text: parent.text; color: BrandTheme.zoomBlue; font.bold: true; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        onClicked: room.testSpeakerTone()
                    }
                }
            }
        }

        // 4. Network & ZR-CSAPI Diagnostics
        Rectangle {
            Layout.fillWidth: true
            height: 140
            radius: 18
            color: BrandTheme.cardBg
            border.color: BrandTheme.borderSlate
            border.width: 1

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 20
                spacing: 8

                RowLayout {
                    Layout.fillWidth: true
                    Text { text: "NETWORK & AV INTEGRATION"; color: BrandTheme.textSecondary; font.pixelSize: 11; font.bold: true }
                    Item { Layout.fillWidth: true }
                    Rectangle {
                        width: 60; height: 20; radius: 10
                        color: Qt.rgba(0, 196/255, 140/255, 0.15)
                        Text { anchors.centerIn: parent; text: "Online"; color: BrandTheme.emeraldGreen; font.pixelSize: 10; font.bold: true }
                    }
                }
                Text { text: "Appliance IP: " + room.ipAddress; color: BrandTheme.textPrimary; font.pixelSize: 13 }
                Text { text: "ZR-CSAPI AV Protocol: TCP Port 2244 (Crestron / Extron)"; color: BrandTheme.emeraldGreen; font.pixelSize: 13; font.bold: true }
                Text { text: "Pairing PIN: " + room.pairingPin; color: BrandTheme.textSecondary; font.pixelSize: 13 }
            }
        }
    }
}
