import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ScrollView {
    id: root
    contentWidth: availableWidth
    contentHeight: form.height + 48
    clip: true
    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

    ColumnLayout {
        id: form
        width: Math.min(520, root.availableWidth - 40)
        x: (root.availableWidth - width) / 2
        y: 24
        spacing: 24

        // Title Header
        ColumnLayout {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignHCenter
            spacing: 6

            Text {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: room.pairingSupported ? "Zoom Rooms Controller Pairing" : "Zoom Meeting SDK Endpoint"
                color: BrandTheme.textPrimary
                font.pixelSize: 22
                font.bold: true
                Layout.alignment: Qt.AlignHCenter
            }

            Text {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: room.pairingSupported
                      ? "Enter the 16-character Activation Code from your Zoom Admin Portal"
                      : "Credentials are protected by Ubuntu Keyring; meeting JWTs are generated automatically"
                color: BrandTheme.textSecondary
                font.pixelSize: 13
                Layout.alignment: Qt.AlignHCenter
            }
        }

        // Active Status Card (When Connected)
        Rectangle {
            Layout.fillWidth: true
            height: 140
            radius: 18
            color: BrandTheme.cardBg
            border.color: room.zrcStatus === "CONNECTED" ? BrandTheme.emeraldGreen : BrandTheme.borderSlate
            border.width: room.zrcStatus === "CONNECTED" ? 2 : 1
            visible: room.zrcStatus === "CONNECTED"

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 20
                spacing: 12

                RowLayout {
                    spacing: 12
                    Rectangle {
                        width: 40
                        height: 40
                        radius: 10
                        color: BrandTheme.fieldTint
                        Text { anchors.centerIn: parent; text: "✓"; color: BrandTheme.emeraldGreen; font.pixelSize: 22; font.bold: true }
                    }
                    ColumnLayout {
                        Text {
                            text: room.zrcPairedRoomName
                            color: BrandTheme.textPrimary
                            font.pixelSize: 18
                            font.bold: true
                        }
                        Text {
                            text: room.pairingSupported
                                  ? "Paired via Zoom Rooms Controller SDK"
                                  : "Authenticated with the public Zoom Meeting SDK"
                            color: BrandTheme.emeraldGreen
                            font.pixelSize: 12
                            font.bold: true
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    Button {
                        Layout.fillWidth: true
                        implicitHeight: 42
                        text: "Start Instant Meeting"
                        font.bold: true
                        contentItem: Text {
                            text: parent.text; font: parent.font; color: BrandTheme.primaryText; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                        }
                        background: Rectangle { radius: 10; color: BrandTheme.zoomBlue }
                        visible: room.pairingSupported
                        onClicked: room.startInstantMeeting()
                    }
                    Button {
                        Layout.preferredWidth: 120
                        implicitHeight: 42
                        text: "Unpair"
                        font.bold: true
                        contentItem: Text {
                            text: parent.text; font: parent.font; color: BrandTheme.coralPink; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                        }
                        background: Rectangle { radius: 10; color: BrandTheme.fieldTint; border.color: BrandTheme.coralPink }
                        visible: room.pairingSupported
                        onClicked: room.unpairRoom()
                    }
                }
            }
        }

        // Activation Code Entry (When Unpaired)
        Rectangle {
            Layout.fillWidth: true
            height: 220
            radius: 20
            color: BrandTheme.cardBg
            border.color: BrandTheme.borderSlate
            border.width: 1
            visible: room.zrcStatus !== "CONNECTED" && room.pairingSupported

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 24
                spacing: 16

                Text {
                    text: "Activation Code"
                    color: BrandTheme.textSecondary
                    font.pixelSize: 12
                    font.bold: true
                }

                Rectangle {
                    Layout.fillWidth: true
                    height: 56
                    radius: 12
                    color: BrandTheme.midnightBlue
                    border.color: BrandTheme.borderSlate
                    border.width: 1

                    TextInput {
                        id: codeInput
                        anchors.fill: parent
                        anchors.margins: 14
                        font.pixelSize: 22
                        font.bold: true
                        font.family: "Monospace"
                        color: BrandTheme.textPrimary
                        horizontalAlignment: TextInput.AlignHCenter
                        verticalAlignment: TextInput.AlignVCenter
                        maximumLength: 19

                        Text {
                            anchors.centerIn: parent
                            text: "XXXX-XXXX-XXXX-XXXX"
                            color: BrandTheme.text
                            font.pixelSize: 20
                            font.family: "Monospace"
                            visible: codeInput.text === ""
                        }

                        onTextChanged: {
                            // Auto-format with dashes
                            var raw = text.replace(/-/g, "").toUpperCase()
                            if (raw.length > 16) raw = raw.substring(0, 16)
                            var formatted = ""
                            for (var i = 0; i < raw.length; i++) {
                                if (i > 0 && i % 4 === 0) formatted += "-"
                                formatted += raw[i]
                            }
                            if (formatted !== text) {
                                text = formatted
                            }
                        }
                    }
                }

                Button {
                    id: pairBtn
                    Layout.fillWidth: true
                    implicitHeight: 52
                    text: room.zrcStatus === "CONNECTING" ? "Connecting to Zoom Cloud..." : "Pair with Zoom Room"
                    font.bold: true
                    font.pixelSize: 15
                    enabled: codeInput.text.length >= 14 && room.zrcStatus !== "CONNECTING"

                    contentItem: Text {
                        text: pairBtn.text
                        font: pairBtn.font
                        color: pairBtn.enabled ? BrandTheme.primaryText : BrandTheme.text
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }

                    background: Rectangle {
                        radius: 12
                        color: pairBtn.enabled ? BrandTheme.zoomBlue : BrandTheme.darkSlate
                    }

                    onClicked: room.pairWithActivationCode(codeInput.text)
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            height: room.meetingSdkCredentialsStored ? 230 : 390
            radius: 20
            color: BrandTheme.cardBg
            border.color: BrandTheme.borderSlate
            border.width: 1
            visible: !room.pairingSupported && room.zrcStatus !== "CONNECTED"

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 24
                spacing: 12

                Text {
                    text: room.meetingSdkCredentialsStored
                          ? "Automatic SDK authentication ready"
                          : "Save Meeting SDK credentials"
                    color: BrandTheme.textPrimary
                    font.pixelSize: 18
                    font.bold: true
                }
                Text {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: room.meetingSdkCredentialsStored
                          ? "Choose Join meeting to enter a meeting ID. OpenRoom generates authentication tokens in memory and continues through the existing SDK join flow."
                          : "Enter the Client ID and Client Secret from your Zoom Meeting SDK app. The secret is encrypted by Ubuntu Keyring and is never written to OpenRoom settings or logs."
                    color: BrandTheme.textSecondary
                    font.pixelSize: 13
                }
                Rectangle {
                    Layout.fillWidth: true
                    height: 48
                    radius: 10
                    color: BrandTheme.midnightBlue
                    border.color: BrandTheme.borderSlate
                    visible: !room.meetingSdkCredentialsStored

                    TextInput {
                        id: clientIdInput
                        anchors.fill: parent
                        anchors.margins: 12
                        color: BrandTheme.textPrimary
                        font.pixelSize: 14
                        selectByMouse: true
                        clip: true
                        inputMethodHints: Qt.ImhNoPredictiveText

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: "Zoom Client ID"
                            color: BrandTheme.text
                            visible: clientIdInput.text.length === 0
                        }
                    }
                }
                Rectangle {
                    Layout.fillWidth: true
                    height: 48
                    radius: 10
                    color: BrandTheme.midnightBlue
                    border.color: BrandTheme.borderSlate
                    visible: !room.meetingSdkCredentialsStored

                    TextInput {
                        id: clientSecretInput
                        anchors.fill: parent
                        anchors.margins: 12
                        color: BrandTheme.textPrimary
                        font.pixelSize: 14
                        echoMode: TextInput.Password
                        passwordCharacter: "•"
                        selectByMouse: true
                        clip: true
                        inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhSensitiveData

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: "Zoom Client Secret"
                            color: BrandTheme.text
                            visible: clientSecretInput.text.length === 0
                        }
                    }
                }
                Button {
                    id: saveCredentialsButton
                    Layout.fillWidth: true
                    implicitHeight: 46
                    text: "Save securely and enable automatic join"
                    enabled: clientIdInput.text.trim().length > 0 && clientSecretInput.text.length > 0
                    visible: !room.meetingSdkCredentialsStored
                    font.bold: true
                    contentItem: Text {
                        text: saveCredentialsButton.text
                        font: saveCredentialsButton.font
                        color: saveCredentialsButton.enabled ? BrandTheme.primaryText : BrandTheme.text
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        radius: 10
                        color: saveCredentialsButton.enabled ? BrandTheme.buttonTint : BrandTheme.fieldTint
                    }
                    onClicked: {
                        if (room.saveMeetingSdkCredentials(clientIdInput.text, clientSecretInput.text)) {
                            clientIdInput.clear()
                            clientSecretInput.clear()
                        }
                    }
                }
                Text {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: room.meetingSdkCredentialStatus
                    color: room.meetingSdkCredentialsStored ? BrandTheme.emeraldGreen : BrandTheme.text
                    font.pixelSize: 12
                    font.bold: true
                }
                Button {
                    id: removeCredentialsButton
                    Layout.fillWidth: true
                    implicitHeight: 42
                    text: "Remove stored credentials"
                    visible: room.meetingSdkCredentialsStored
                    font.bold: true
                    contentItem: Text {
                        text: removeCredentialsButton.text
                        font: removeCredentialsButton.font
                        color: BrandTheme.coralPink
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        radius: 10
                        color: BrandTheme.fieldTint
                        border.color: BrandTheme.coralPink
                    }
                    onClicked: room.clearMeetingSdkCredentials()
                }
                Text {
                    text: "Backend: Zoom Meeting SDK for Linux ARM64"
                    color: BrandTheme.zoomBlue
                    font.pixelSize: 11
                    font.bold: true
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            height: !room.oauthCredentialsStored ? 410
                    : room.oauthVerificationUrl.length > 0 ? 360
                    : room.oauthAuthorized ? 235 : 285
            radius: 20
            color: BrandTheme.cardBg
            border.color: BrandTheme.borderSlate
            border.width: 1
            visible: !room.pairingSupported

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 24
                spacing: 12

                Text {
                    text: room.oauthAuthorized
                          ? "Automatic recording permission ready"
                          : "OAuth recording permission"
                    color: BrandTheme.textPrimary
                    font.pixelSize: 18
                    font.bold: true
                }
                Text {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: "A public Zoom OAuth app can request the short-lived local-recording join token used for participant video. Add the local recording token read scope and enable Use App on Device."
                    color: BrandTheme.textSecondary
                    font.pixelSize: 13
                }
                Rectangle {
                    Layout.fillWidth: true
                    height: 48
                    radius: 10
                    color: BrandTheme.midnightBlue
                    border.color: BrandTheme.borderSlate
                    visible: !room.oauthCredentialsStored

                    TextInput {
                        id: oauthClientIdInput
                        objectName: "oauthClientIdInput"
                        anchors.fill: parent
                        anchors.margins: 12
                        color: BrandTheme.textPrimary
                        font.pixelSize: 14
                        selectByMouse: true
                        clip: true
                        inputMethodHints: Qt.ImhNoPredictiveText
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: "OAuth Client ID"
                            color: BrandTheme.text
                            visible: oauthClientIdInput.text.length === 0
                        }
                    }
                }
                Rectangle {
                    Layout.fillWidth: true
                    height: 48
                    radius: 10
                    color: BrandTheme.midnightBlue
                    border.color: BrandTheme.borderSlate
                    visible: !room.oauthCredentialsStored

                    TextInput {
                        id: oauthClientSecretInput
                        objectName: "oauthClientSecretInput"
                        anchors.fill: parent
                        anchors.margins: 12
                        color: BrandTheme.textPrimary
                        font.pixelSize: 14
                        echoMode: TextInput.Password
                        passwordCharacter: "•"
                        selectByMouse: true
                        clip: true
                        inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhSensitiveData
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: "OAuth Client Secret"
                            color: BrandTheme.text
                            visible: oauthClientSecretInput.text.length === 0
                        }
                    }
                }
                Button {
                    id: saveOAuthCredentialsButton
                    objectName: "saveOAuthCredentialsButton"
                    Layout.fillWidth: true
                    implicitHeight: 46
                    text: "Save OAuth credentials in keyring"
                    enabled: oauthClientIdInput.text.trim().length > 0
                             && oauthClientSecretInput.text.length > 0
                    visible: !room.oauthCredentialsStored
                    font.bold: true
                    contentItem: Text {
                        text: saveOAuthCredentialsButton.text
                        font: saveOAuthCredentialsButton.font
                        color: saveOAuthCredentialsButton.enabled ? BrandTheme.primaryText : BrandTheme.text
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        radius: 10
                        color: saveOAuthCredentialsButton.enabled ? BrandTheme.buttonTint : BrandTheme.fieldTint
                    }
                    onClicked: {
                        if (room.saveOAuthCredentials(oauthClientIdInput.text, oauthClientSecretInput.text)) {
                            oauthClientIdInput.clear()
                            oauthClientSecretInput.clear()
                        }
                    }
                }
                Button {
                    id: authorizeOAuthButton
                    objectName: "authorizeOAuthButton"
                    Layout.fillWidth: true
                    implicitHeight: 46
                    text: room.oauthAuthorized ? "Reauthorize with Zoom" : "Authorize this device with Zoom"
                    visible: room.oauthCredentialsStored && room.oauthVerificationUrl.length === 0
                    font.bold: true
                    contentItem: Text {
                        text: authorizeOAuthButton.text
                        font: authorizeOAuthButton.font
                        color: BrandTheme.primaryText
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle { radius: 10; color: BrandTheme.buttonTint }
                    onClicked: room.startOAuthDeviceAuthorization()
                }
                Text {
                    Layout.fillWidth: true
                    visible: room.oauthVerificationUrl.length > 0
                    wrapMode: Text.WrapAnywhere
                    text: "Open: " + room.oauthVerificationUrl
                          + (room.oauthUserCode.length > 0 ? "\nCode: " + room.oauthUserCode : "")
                    color: BrandTheme.zoomBlue
                    font.pixelSize: 14
                    font.bold: true
                }
                Text {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: room.oauthStatus
                    color: room.oauthAuthorized ? BrandTheme.emeraldGreen : BrandTheme.text
                    font.pixelSize: 12
                    font.bold: true
                }
                Button {
                    id: removeOAuthCredentialsButton
                    objectName: "removeOAuthCredentialsButton"
                    Layout.fillWidth: true
                    implicitHeight: 40
                    text: "Remove OAuth credentials and authorization"
                    visible: room.oauthCredentialsStored
                    font.bold: true
                    contentItem: Text {
                        text: removeOAuthCredentialsButton.text
                        font: removeOAuthCredentialsButton.font
                        color: BrandTheme.coralPink
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        radius: 10
                        color: BrandTheme.fieldTint
                        border.color: BrandTheme.coralPink
                    }
                    onClicked: room.clearOAuthCredentials()
                }
            }
        }
    }
}
