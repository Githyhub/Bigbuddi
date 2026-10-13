import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root

    property string authMethod: (room.pairingSupported ? "code" : "credentials")

    ColumnLayout {
        anchors.centerIn: parent
        width: 540
        spacing: 20

        // Title Header
        ColumnLayout {
            Layout.alignment: Qt.AlignHCenter
            spacing: 6

            Text {
                text: room.zrcStatus === "CONNECTED"
                      ? "Zoom Room Authenticated"
                      : "Zoom Authentication & Pairing"
                color: BrandTheme.textPrimary
                font.pixelSize: 24
                font.bold: true
                Layout.alignment: Qt.AlignHCenter
            }

            Text {
                text: room.zrcStatus === "CONNECTED"
                      ? "Appliance is online and ready to start or join meetings"
                      : (room.pairingSupported
                         ? "Authenticate using a direct JWT token or your Zoom Admin portal"
                         : "Authenticate using your Zoom Client ID & Client Secret (password)")
                color: BrandTheme.textSecondary
                font.pixelSize: 13
                Layout.alignment: Qt.AlignHCenter
            }
        }

        // ====================================================================
        // 1. ACTIVE STATUS CARD (When Connected)
        // ====================================================================
        Rectangle {
            Layout.fillWidth: true
            height: 150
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
                    spacing: 14
                    Rectangle {
                        width: 44
                        height: 44
                        radius: 12
                        color: Qt.rgba(0, 196/255, 140/255, 0.15)
                        Text { anchors.centerIn: parent; text: "✓"; color: BrandTheme.emeraldGreen; font.pixelSize: 24; font.bold: true }
                    }
                    ColumnLayout {
                        spacing: 2
                        Text {
                            text: room.zrcPairedRoomName.length > 0 ? room.zrcPairedRoomName : "Zoom Room"
                            color: BrandTheme.textPrimary
                            font.pixelSize: 18
                            font.bold: true
                        }
                        Text {
                            text: room.hasJwtToken
                                  ? (room.jwtStatus.length > 0 ? room.jwtStatus : "Authenticated via Zoom JWT Token")
                                  : (room.pairingSupported ? "Paired via Zoom Rooms Controller SDK" : "Authenticated with Zoom Meeting SDK")
                            color: BrandTheme.emeraldGreen
                            font.pixelSize: 12
                            font.bold: true
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Button {
                        Layout.fillWidth: true
                        implicitHeight: 42
                        text: "Start Instant Meeting 🚀"
                        font.bold: true
                        contentItem: Text {
                            text: parent.text; font: parent.font; color: "#FFFFFF"; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                        }
                        background: Rectangle { radius: 10; color: BrandTheme.zoomBlue }
                        onClicked: room.startInstantMeeting()
                    }

                    Button {
                        Layout.preferredWidth: 130
                        implicitHeight: 42
                        text: "Disconnect"
                        font.bold: true
                        contentItem: Text {
                            text: parent.text; font: parent.font; color: BrandTheme.coralPink; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                        }
                        background: Rectangle { radius: 10; color: Qt.rgba(251/255, 50/255, 126/255, 0.15); border.color: BrandTheme.coralPink }
                        onClicked: {
                            room.clearJwtToken()
                            room.unpairRoom()
                        }
                    }
                }
            }
        }

        // ====================================================================
        // 2. AUTH METHOD SELECTOR (When Unpaired)
        // ====================================================================
        Rectangle {
            Layout.fillWidth: true
            height: 44
            radius: 12
            color: BrandTheme.cardBg
            border.color: BrandTheme.borderSlate
            border.width: 1
            visible: room.zrcStatus !== "CONNECTED" && room.pairingSupported

            RowLayout {
                anchors.fill: parent
                anchors.margins: 4
                spacing: 6

                Button {
                    Layout.fillWidth: true
                    implicitHeight: 36
                    text: room.pairingSupported ? "🔑 Code" : "⚡ Credentials"
                    font.bold: true
                    font.pixelSize: 11

                    contentItem: Text {
                        text: parent.text
                        font: parent.font
                        color: (root.authMethod !== "jwt" && root.authMethod !== "device") ? "#FFFFFF" : BrandTheme.textSecondary
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }

                    background: Rectangle {
                        radius: 8
                        color: (root.authMethod !== "jwt" && root.authMethod !== "device") ? BrandTheme.zoomBlue : "transparent"
                    }

                    onClicked: root.authMethod = (room.pairingSupported ? "code" : "credentials")
                }

                Button {
                    Layout.fillWidth: true
                    implicitHeight: 36
                    text: "🛡️ JWT Token"
                    font.bold: true
                    font.pixelSize: 11

                    contentItem: Text {
                        text: parent.text
                        font: parent.font
                        color: root.authMethod === "jwt" ? "#FFFFFF" : BrandTheme.textSecondary
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }

                    background: Rectangle {
                        radius: 8
                        color: root.authMethod === "jwt" ? BrandTheme.zoomBlue : "transparent"
                    }

                    onClicked: root.authMethod = "jwt"
                }

                Button {
                    Layout.fillWidth: true
                    implicitHeight: 36
                    text: "📲 Device OAuth"
                    font.bold: true
                    font.pixelSize: 11

                    contentItem: Text {
                        text: parent.text
                        font: parent.font
                        color: root.authMethod === "device" ? "#FFFFFF" : BrandTheme.textSecondary
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }

                    background: Rectangle {
                        radius: 8
                        color: root.authMethod === "device" ? BrandTheme.zoomBlue : "transparent"
                    }

                    onClicked: root.authMethod = "device"
                }
            }
        }

        // ====================================================================
        // 3. JWT TOKEN OPTION CARD
        // ====================================================================
        Rectangle {
            Layout.fillWidth: true
            height: 290
            radius: 18
            color: BrandTheme.cardBg
            border.color: BrandTheme.borderSlate
            border.width: 1
            visible: room.zrcStatus !== "CONNECTED" && root.authMethod === "jwt" && room.pairingSupported

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 22
                spacing: 12

                RowLayout {
                    Layout.fillWidth: true
                    ColumnLayout {
                        spacing: 2
                        Text {
                            text: "Zoom Meeting SDK / App JWT Token"
                            color: BrandTheme.textPrimary
                            font.pixelSize: 16
                            font.bold: true
                        }
                        Text {
                            text: "Paste a signed HS256 JWT from Zoom Marketplace or CLI (--jwt option)"
                            color: BrandTheme.textSecondary
                            font.pixelSize: 11
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    height: 84
                    radius: 10
                    color: BrandTheme.midnightBlue
                    border.color: BrandTheme.borderSlate
                    border.width: 1

                    ScrollView {
                        anchors.fill: parent
                        anchors.margins: 8

                        TextArea {
                            id: jwtInputField
                            placeholderText: "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9..."
                            placeholderTextColor: BrandTheme.textMuted
                            color: BrandTheme.textPrimary
                            font.pixelSize: 12
                            font.family: "Monospace, monospace"
                            wrapMode: Text.WrapAnywhere
                            selectByMouse: true
                            text: room.jwtToken
                        }
                    }
                }

                // Status message
                Text {
                    Layout.fillWidth: true
                    visible: room.jwtStatus.length > 0
                    text: room.jwtStatus
                    color: room.jwtStatus.indexOf("expired") !== -1 || room.jwtStatus.indexOf("Invalid") !== -1
                           ? BrandTheme.coralPink : BrandTheme.emeraldGreen
                    font.pixelSize: 11
                    font.bold: true
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Button {
                        id: authJwtBtn
                        Layout.fillWidth: true
                        implicitHeight: 46
                        text: "Authenticate with JWT 🚀"
                        font.bold: true
                        font.pixelSize: 14
                        enabled: jwtInputField.text.trim().length > 0

                        contentItem: Text {
                            text: authJwtBtn.text
                            font: authJwtBtn.font
                            color: authJwtBtn.enabled ? "#FFFFFF" : BrandTheme.textMuted
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }

                        background: Rectangle {
                            radius: 10
                            color: authJwtBtn.enabled ? BrandTheme.zoomBlue : BrandTheme.darkSlate
                        }

                        onClicked: room.authenticateWithJwt(jwtInputField.text.trim())
                    }

                    Button {
                        implicitWidth: 80
                        implicitHeight: 46
                        text: "Clear"
                        font.bold: true
                        font.pixelSize: 12

                        contentItem: Text {
                            text: parent.text
                            color: BrandTheme.textSecondary
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }

                        background: Rectangle {
                            radius: 10
                            color: BrandTheme.darkSlate
                            border.color: BrandTheme.borderSlate
                        }

                        onClicked: {
                            jwtInputField.text = ""
                            room.clearJwtToken()
                        }
                    }
                }

                Text {
                    text: "Tip: You can also start the appliance with: ./run.sh --jwt <token>"
                    color: BrandTheme.textMuted
                    font.pixelSize: 10
                }
            }
        }

        // ====================================================================
        // 3.5 DEVICE OAUTH (RFC 8628) CARD
        // ====================================================================
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: deviceOAuthCol.implicitHeight + 36
            radius: 18
            color: BrandTheme.cardBg
            border.color: BrandTheme.borderSlate
            border.width: 1
            visible: room.zrcStatus !== "CONNECTED" && root.authMethod === "device" && room.pairingSupported

            ColumnLayout {
                id: deviceOAuthCol
                anchors.fill: parent
                anchors.margins: 20
                spacing: 12

                RowLayout {
                    Layout.fillWidth: true
                    ColumnLayout {
                        spacing: 2
                        Text {
                            text: "Zoom Device OAuth (RFC 8628)"
                            color: BrandTheme.textPrimary
                            font.pixelSize: 16
                            font.bold: true
                        }
                        Text {
                            text: "Authorize OpenRoom from your phone or laptop using a code or URL"
                            color: BrandTheme.textSecondary
                            font.pixelSize: 11
                        }
                    }
                }

                // Initial State: Enter Client ID and Request Code
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    visible: !room.deviceOAuthActive || room.deviceOAuthStatus === "IDLE"

                    Rectangle {
                        Layout.fillWidth: true
                        height: 46
                        radius: 10
                        color: BrandTheme.midnightBlue
                        border.color: BrandTheme.borderSlate
                        border.width: 1

                        TextInput {
                            id: deviceClientIdInput
                            anchors.fill: parent
                            anchors.margins: 12
                            font.pixelSize: 13
                            color: BrandTheme.textPrimary
                            verticalAlignment: TextInput.AlignVCenter
                            property string placeholderText: "Enter Zoom Client ID (or leave blank for demo)"
                            Text {
                                anchors.fill: parent
                                text: deviceClientIdInput.placeholderText
                                color: BrandTheme.textMuted
                                font.pixelSize: 12
                                verticalAlignment: Text.AlignVCenter
                                visible: deviceClientIdInput.text === ""
                            }
                        }
                    }

                    Button {
                        Layout.fillWidth: true
                        implicitHeight: 44
                        text: "Request Device Code 📲"
                        font.bold: true
                        font.pixelSize: 13
                        contentItem: Text {
                            text: parent.text; font: parent.font; color: "#FFFFFF"
                            horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                        }
                        background: Rectangle { radius: 10; color: BrandTheme.zoomBlue }
                        onClicked: room.startDeviceOAuth(deviceClientIdInput.text.trim())
                    }
                }

                // Active / Pending State: Show Code, URL, and Status
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    visible: room.deviceOAuthActive && room.deviceOAuthStatus === "PENDING"

                    Rectangle {
                        Layout.fillWidth: true
                        height: 96
                        radius: 14
                        color: BrandTheme.midnightBlue
                        border.color: BrandTheme.zoomBlue
                        border.width: 2

                        ColumnLayout {
                            anchors.centerIn: parent
                            spacing: 4

                            Text {
                                text: "USER CODE"
                                color: BrandTheme.textMuted
                                font.pixelSize: 11
                                font.bold: true
                                Layout.alignment: Qt.AlignHCenter
                            }

                            Text {
                                text: room.deviceOAuthUserCode.length > 0 ? room.deviceOAuthUserCode : "----"
                                color: "#FFFFFF"
                                font.pixelSize: 28
                                font.bold: true
                                font.family: "Monospace"
                                font.letterSpacing: 2
                                Layout.alignment: Qt.AlignHCenter
                            }

                            Text {
                                text: "Go to: " + room.deviceOAuthVerificationUri
                                color: BrandTheme.zoomBlue
                                font.pixelSize: 12
                                font.bold: true
                                Layout.alignment: Qt.AlignHCenter
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Rectangle {
                            width: 10
                            height: 10
                            radius: 5
                            color: BrandTheme.amber
                            SequentialAnimation on opacity {
                                running: room.deviceOAuthActive && pairingRoot.visible
                                loops: Animation.Infinite
                                OpacityAnimator { to: 0.3; duration: 800 }
                                OpacityAnimator { to: 1.0; duration: 800 }
                            }
                        }

                        Text {
                            text: "Waiting for approval (" + Math.floor(room.deviceOAuthExpiresIn / 60) + "m " + (room.deviceOAuthExpiresIn % 60) + "s remaining)..."
                            color: BrandTheme.amber
                            font.pixelSize: 11
                            Layout.fillWidth: true
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Button {
                            Layout.fillWidth: true
                            implicitHeight: 38
                            text: "Simulate Mobile Approval (Test) ✓"
                            font.bold: true
                            font.pixelSize: 11
                            contentItem: Text {
                                text: parent.text; font: parent.font; color: "#FFFFFF"
                                horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                            }
                            background: Rectangle { radius: 8; color: BrandTheme.emeraldGreen }
                            onClicked: room.simulateDeviceOAuthApprove()
                        }

                        Button {
                            implicitWidth: 90
                            implicitHeight: 38
                            text: "Cancel"
                            font.bold: true
                            font.pixelSize: 11
                            contentItem: Text {
                                text: parent.text; font: parent.font; color: BrandTheme.coralPink
                                horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                            }
                            background: Rectangle { radius: 8; color: BrandTheme.darkSlate; border.color: BrandTheme.borderSlate }
                            onClicked: room.cancelDeviceOAuth()
                        }
                    }
                }

                // Anonymous Join & Policy Note
                Rectangle {
                    Layout.fillWidth: true
                    height: 48
                    radius: 10
                    color: Qt.rgba(14/255, 113/255, 235/255, 0.08)
                    border.color: Qt.rgba(14/255, 113/255, 235/255, 0.25)
                    border.width: 1

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 8
                        spacing: 8
                        Text { text: "💡"; font.pixelSize: 14 }
                        Text {
                            text: "External meetings: Submit 'Request Anonymous Join Exception' on Zoom Marketplace to allow unauthenticated participants to join without error 4012."
                            color: BrandTheme.textSecondary
                            font.pixelSize: 10
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                        }
                    }
                }
            }
        }

        // ====================================================================
        // 4. ACTIVATION CODE ENTRY (When Unpaired and Code Mode)
        // ====================================================================
        Rectangle {
            Layout.fillWidth: true
            height: 220
            radius: 20
            color: BrandTheme.cardBg
            border.color: BrandTheme.borderSlate
            border.width: 1
            visible: room.zrcStatus !== "CONNECTED" && root.authMethod === "code" && room.pairingSupported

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
                            color: BrandTheme.textMuted
                            font.pixelSize: 20
                            font.family: "Monospace"
                            visible: codeInput.text === ""
                        }

                        onTextChanged: {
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
                        color: pairBtn.enabled ? "#FFFFFF" : BrandTheme.textMuted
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

        // ====================================================================
        // ====================================================================
        // 5. MEETING SDK CREDENTIALS CARD
        // ====================================================================
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: credsCol.implicitHeight + 48
            radius: 20
            color: BrandTheme.cardBg
            border.color: BrandTheme.borderSlate
            border.width: 1
            visible: !room.pairingSupported && room.zrcStatus !== "CONNECTED"

            property bool showSecret: false

            ColumnLayout {
                id: credsCol
                anchors.fill: parent
                anchors.margins: 24
                spacing: 14

                Text {
                    text: "Zoom Meeting SDK Authentication"
                    color: BrandTheme.textPrimary
                    font.pixelSize: 18
                    font.bold: true
                }

                Text {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: "Authenticate with your Zoom Client ID and Client Secret (password) from your Zoom Marketplace app."
                    color: BrandTheme.textSecondary
                    font.pixelSize: 12
                }

                // Client ID Field
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4

                    Text {
                        text: "Client ID (SDK Key)"
                        color: BrandTheme.textSecondary
                        font.pixelSize: 11
                        font.bold: true
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        height: 46
                        radius: 10
                        color: BrandTheme.midnightBlue
                        border.color: BrandTheme.borderSlate

                        TextInput {
                            id: clientIdInput
                            anchors.fill: parent
                            anchors.margins: 12
                            color: BrandTheme.textPrimary
                            font.pixelSize: 13
                            selectByMouse: true
                            clip: true
                            inputMethodHints: Qt.ImhNoPredictiveText
                            text: room.meetingSdkClientId

                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: "Enter Zoom Client ID"
                                color: BrandTheme.textMuted
                                font.pixelSize: 12
                                visible: clientIdInput.text.length === 0
                            }
                        }
                    }
                }

                // Client Secret / Password Field
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4

                    Text {
                        text: "Client Secret / Password"
                        color: BrandTheme.textSecondary
                        font.pixelSize: 11
                        font.bold: true
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        height: 46
                        radius: 10
                        color: BrandTheme.midnightBlue
                        border.color: BrandTheme.borderSlate

                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 4
                            spacing: 8

                            TextInput {
                                id: clientSecretInput
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                leftPadding: 8
                                color: BrandTheme.textPrimary
                                font.pixelSize: 13
                                echoMode: credsCol.parent.showSecret ? TextInput.Normal : TextInput.Password
                                passwordCharacter: "•"
                                selectByMouse: true
                                clip: true
                                verticalAlignment: TextInput.AlignVCenter
                                inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhSensitiveData

                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    leftPadding: 8
                                    text: room.meetingSdkCredentialsStored ? "•••••••••••••••• (Saved in Keyring - enter new to change)" : "Enter Zoom Client Secret"
                                    color: BrandTheme.textMuted
                                    font.pixelSize: 12
                                    visible: clientSecretInput.text.length === 0
                                }
                            }

                            Button {
                                implicitWidth: 60
                                Layout.fillHeight: true
                                text: credsCol.parent.showSecret ? "Hide" : "Show"
                                font.pixelSize: 11
                                font.bold: true
                                contentItem: Text {
                                    text: parent.text; font: parent.font; color: BrandTheme.textSecondary
                                    horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                                }
                                background: Rectangle {
                                    radius: 6; color: BrandTheme.darkSlate
                                }
                                onClicked: credsCol.parent.showSecret = !credsCol.parent.showSecret
                            }
                        }
                    }
                }

                // Status message
                Text {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: room.meetingSdkCredentialStatus.length > 0
                          ? room.meetingSdkCredentialStatus
                          : (room.meetingSdkCredentialsStored ? "Credentials saved in Ubuntu Keyring" : "Ready to authenticate")
                    color: room.zrcStatus === "ERROR" ? BrandTheme.coralPink
                          : (room.meetingSdkCredentialsStored ? BrandTheme.emeraldGreen : BrandTheme.amber)
                    font.pixelSize: 12
                    font.bold: true
                }

                // Action Buttons
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Button {
                        id: authCredentialsBtn
                        Layout.fillWidth: true
                        implicitHeight: 46
                        text: room.zrcStatus === "AUTHENTICATING" ? "Authenticating with Zoom..." : "Authenticate SDK 🚀"
                        enabled: clientIdInput.text.trim().length > 0 && (clientSecretInput.text.length > 0 || room.meetingSdkCredentialsStored) && room.zrcStatus !== "AUTHENTICATING"
                        font.bold: true
                        font.pixelSize: 13
                        contentItem: Text {
                            text: authCredentialsBtn.text
                            font: authCredentialsBtn.font
                            color: authCredentialsBtn.enabled ? "#FFFFFF" : BrandTheme.textMuted
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                        background: Rectangle {
                            radius: 10
                            color: authCredentialsBtn.enabled ? BrandTheme.zoomBlue : BrandTheme.darkSlate
                        }
                        onClicked: {
                            room.authenticateWithCredentials(clientIdInput.text.trim(), clientSecretInput.text.trim())
                            if (clientSecretInput.text.length > 0) {
                                clientSecretInput.clear()
                            }
                        }
                    }

                    Button {
                        id: removeCredentialsBtn
                        implicitWidth: 140
                        implicitHeight: 46
                        text: "Clear Credentials"
                        visible: room.meetingSdkCredentialsStored
                        font.bold: true
                        font.pixelSize: 12
                        contentItem: Text {
                            text: removeCredentialsBtn.text
                            font: removeCredentialsBtn.font
                            color: BrandTheme.coralPink
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                        background: Rectangle {
                            radius: 10
                            color: Qt.rgba(251/255, 50/255, 126/255, 0.12)
                            border.color: BrandTheme.coralPink
                        }
                        onClicked: {
                            clientSecretInput.clear()
                            room.clearMeetingSdkCredentials()
                        }
                    }
                }
            }
        }
    }
}
