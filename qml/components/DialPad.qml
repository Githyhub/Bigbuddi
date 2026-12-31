import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ScrollView {
    id: root
    property string joinError: ""
    property string activeField: "meeting"
    readonly property bool compact: height < 620
    contentWidth: availableWidth
    contentHeight: form.height + (compact ? 24 : 48)
    clip: true
    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

    function enterKey(input, digit) {
        var position = input.cursorPosition
        input.insert(position, digit)
        // Programmatic insertion into a masked TextInput does not move its cursor.
        var next = position + digit.length
        while (next < input.inputMask.length && input.inputMask.charAt(next) === " ")
            ++next
        input.cursorPosition = Math.min(next, input.length)
        input.forceActiveFocus()
    }

    onVisibleChanged: {
        if (visible) {
            activeField = "meeting"
            dialInput.forceActiveFocus()
        }
    }

    ColumnLayout {
        id: form
        width: Math.min(400, root.availableWidth - 40)
        x: (root.availableWidth - width) / 2
        y: root.compact ? 12 : 24
        spacing: root.compact ? 8 : 14

        Text {
            text: "Join a meeting"
            color: BrandTheme.textPrimary
            font.pixelSize: 26
            font.bold: true
        }
        Text {
            Layout.fillWidth: true
            text: "Enter a meeting ID. Add a passcode only if the host requires one."
            wrapMode: Text.WordWrap
            color: BrandTheme.textSecondary
            font.pixelSize: 13
        }
        Text { text: "MEETING ID"; color: BrandTheme.textSecondary; font.pixelSize: 11; font.bold: true; font.letterSpacing: 1 }

        // Meeting ID input.
        Rectangle {
            id: meetingIdBox
            Layout.fillWidth: true
            height: root.compact ? 56 : 64
            radius: 16
            color: BrandTheme.cardBg
            border.color: root.activeField === "meeting" ? BrandTheme.zoomBlue : BrandTheme.borderSlate
            border.width: root.activeField === "meeting" ? 2 : 1

            TextInput {
                id: dialInput
                objectName: "meetingInput"
                anchors.fill: parent
                anchors.leftMargin: 20
                anchors.rightMargin: 20
                verticalAlignment: TextInput.AlignVCenter
                horizontalAlignment: TextInput.AlignHCenter
                font.pixelSize: 26
                font.bold: true
                color: BrandTheme.textPrimary
                clip: true
                inputMethodHints: Qt.ImhDigitsOnly
                inputMask: "999 9999 9999; "
                onActiveFocusChanged: {
                    if (activeFocus) root.activeField = "meeting"
                }

                Text {
                    anchors.centerIn: parent
                    text: "Meeting ID  •  123 4567 8901"
                    color: BrandTheme.text
                    font.pixelSize: 16
                    visible: dialInput.text.trim().length === 0
                }
            }
        }

        Text { text: "PASSCODE · OPTIONAL"; color: BrandTheme.textSecondary; font.pixelSize: 11; font.bold: true; font.letterSpacing: 1 }

        Rectangle {
            Layout.fillWidth: true
            height: 48
            radius: 12
            color: BrandTheme.cardBg
            border.color: root.activeField === "passcode" ? BrandTheme.zoomBlue : BrandTheme.borderSlate
            border.width: root.activeField === "passcode" ? 2 : 1

            TextInput {
                id: passcodeInput
                objectName: "passcodeInput"
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                verticalAlignment: TextInput.AlignVCenter
                horizontalAlignment: TextInput.AlignHCenter
                font.pixelSize: 16
                color: BrandTheme.textPrimary
                echoMode: TextInput.Password
                passwordCharacter: "•"
                clip: true
                inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhSensitiveData
                onActiveFocusChanged: {
                    if (activeFocus) root.activeField = "passcode"
                }

                Text {
                    anchors.centerIn: parent
                    text: "Meeting passcode (if required)"
                    color: BrandTheme.text
                    font.pixelSize: 14
                    visible: passcodeInput.text === ""
                }
            }
        }

        // Keypad Grid
        GridLayout {
            Layout.fillWidth: true
            columns: 3
            rowSpacing: 8
            columnSpacing: 8

            Repeater {
                model: ["1", "2", "3", "4", "5", "6", "7", "8", "9", "*", "0", "#"]

                Button {
                    id: keyBtn
                    objectName: "key" + modelData
                    Layout.fillWidth: true
                    implicitHeight: root.compact ? 48 : 56
                    focusPolicy: Qt.NoFocus
                    text: modelData
                    font.pixelSize: 24
                    font.bold: true

                    contentItem: Text {
                        text: keyBtn.text
                        font: keyBtn.font
                        color: BrandTheme.primaryText
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }

                    background: Rectangle {
                        radius: 14
                        color: keyBtn.down || keyBtn.hovered ? BrandTheme.hoverTint : BrandTheme.buttonTint
                        border.color: BrandTheme.borderSlate
                        border.width: 1
                    }

                    onClicked: {
                        if (root.activeField === "passcode") {
                            root.enterKey(passcodeInput, modelData)
                        } else if (modelData >= "0" && modelData <= "9") {
                            root.enterKey(dialInput, modelData)
                        }
                    }
                }
            }
        }

        // Action Buttons
        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            Button {
                id: clearBtn
                Layout.preferredWidth: 100
                implicitHeight: 56
                text: "Clear"
                font.bold: true

                contentItem: Text {
                    text: clearBtn.text
                    font: clearBtn.font
                    color: BrandTheme.textSecondary
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                background: Rectangle {
                    radius: 14
                    color: BrandTheme.darkSlate
                    border.color: BrandTheme.borderSlate
                }
                onClicked: {
                    dialInput.clear()
                    passcodeInput.clear()
                    root.activeField = "meeting"
                    dialInput.forceActiveFocus()
                }
            }

            Button {
                id: joinBtn
                objectName: "joinButton"
                Layout.fillWidth: true
                implicitHeight: 56
                text: "Join Meeting"
                font.bold: true
                font.pixelSize: 16

                contentItem: Text {
                    text: joinBtn.text
                    font: joinBtn.font
                    color: BrandTheme.primaryText
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                background: Rectangle {
                    radius: 14
                    color: joinBtn.down ? BrandTheme.hoverTint : BrandTheme.buttonTint
                }
                onClicked: {
                    if (dialInput.text.trim().length > 0) {
                        root.joinError = ""
                        if (room.joinMeeting(dialInput.text, passcodeInput.text)) {
                            dialInput.clear()
                            passcodeInput.clear()
                            root.activeField = "meeting"
                        } else {
                            root.joinError = room.meetingToolError
                        }
                    }
                }
            }
        }

        Text {
            Layout.fillWidth: true
            visible: root.joinError.length > 0
            text: root.joinError
            textFormat: Text.PlainText
            wrapMode: Text.WordWrap
            color: "#ffe1e8"
        }

        // Instant Meeting Quick Action
        Button {
            id: instantBtn
            visible: room.pairingSupported
            Layout.fillWidth: true
            implicitHeight: 52
            text: "⚡ Start Instant Meeting"
            font.bold: true
            font.pixelSize: 15

            contentItem: Text {
                text: instantBtn.text
                font: instantBtn.font
                color: BrandTheme.textPrimary
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }
            background: Rectangle {
                radius: 14
                color: instantBtn.down ? BrandTheme.borderSlate : BrandTheme.cardBg
                border.color: BrandTheme.zoomBlue
                border.width: 1
            }
            onClicked: room.startInstantMeeting()
        }
    }
}
