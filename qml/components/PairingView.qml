import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Control {
    id: root
    objectName: "zoomAuthenticationView"
    signal closeRequested()

    readonly property bool compact: width < 620
    readonly property color ink: "#12223e"
    readonly property color muted: "#52627a"
    readonly property color blue: "#245de0"
    readonly property color border: "#dae4f1"
    readonly property bool connected: room.zrcStatus === "CONNECTED"
    readonly property bool connecting: room.zrcStatus === "CONNECTING" || room.zrcStatus === "AUTHENTICATING"
    readonly property bool browserPending: room.oauthVerificationUrl.length > 0

    padding: 0
    palette.text: ink
    palette.windowText: ink
    palette.placeholderText: muted
    palette.highlight: blue
    palette.highlightedText: "white"
    background: Rectangle { radius: 22; color: "#111f39"; border.color: "#3f587e" }

    component AuthCard: Control {
        id: card
        default property alias rows: body.data
        property string heading
        property string status
        property bool ready: false
        Layout.fillWidth: true
        Layout.preferredWidth: 1
        Layout.minimumWidth: 0
        Layout.alignment: Qt.AlignTop
        padding: root.compact ? 14 : 20
        implicitHeight: implicitContentHeight + topPadding + bottomPadding
        background: Rectangle { radius: 14; color: "white"; border.color: root.border }
        contentItem: ColumnLayout {
            spacing: 12
            Text {
                Layout.fillWidth: true
                text: card.heading
                color: root.ink
                font.pixelSize: 19
                font.weight: Font.DemiBold
                wrapMode: Text.WordWrap
            }
            Rectangle {
                Layout.preferredWidth: statusText.implicitWidth + 18
                Layout.preferredHeight: 26
                radius: 7
                color: card.ready ? "#e4f4ed" : "#eaf1fd"
                Text {
                    id: statusText
                    anchors.centerIn: parent
                    text: card.status
                    color: card.ready ? "#176449" : "#2854a0"
                    font.pixelSize: 12
                    font.weight: Font.DemiBold
                }
            }
            ColumnLayout { id: body; Layout.fillWidth: true; spacing: 11 }
        }
    }

    component Copy: Text {
        Layout.fillWidth: true
        color: root.muted
        font.pixelSize: 14
        wrapMode: Text.Wrap
        textFormat: Text.PlainText
    }

    component AuthField: TextField {
        id: field
        Layout.fillWidth: true
        Layout.preferredHeight: 43
        leftPadding: 11
        rightPadding: 11
        selectByMouse: true
        inputMethodHints: Qt.ImhNoPredictiveText
        Accessible.name: placeholderText
        background: Rectangle {
            radius: 8
            color: "#f7faff"
            border.color: field.activeFocus ? root.blue : root.border
        }
    }

    component AccountAction: Button {
        id: action
        property bool primary: false
        Layout.fillWidth: true
        Layout.preferredHeight: 40
        padding: 9
        contentItem: Text {
            text: action.text
            color: !action.enabled ? "#67758b" : action.primary ? "white" : "#204a9f"
            font.pixelSize: 13
            font.weight: Font.DemiBold
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        background: Rectangle {
            radius: 8
            color: !action.enabled ? "#ecf0f7"
                                   : action.primary ? (action.hovered || action.down ? "#1e4dbc" : root.blue)
                                                    : action.hovered || action.down ? "#dde9ff" : "#edf3fe"
            border.color: action.visualFocus ? "#163b97" : action.primary && action.enabled ? "transparent" : "#dbe7fa"
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 7
        spacing: 0

        RowLayout {
            Layout.fillWidth: true
            Layout.margins: root.compact ? 10 : 16
            spacing: 11
            Rectangle {
                Layout.preferredWidth: root.compact ? 35 : 43
                Layout.preferredHeight: width
                radius: 11
                color: "#2a57a4"
                RoomIcon { anchors.centerIn: parent; width: 23; height: 23; kind: "shield" }
            }
            Text {
                Layout.fillWidth: true
                text: room.pairingSupported ? "Pair Zoom Rooms" : "Zoom SDK authentication"
                color: "white"
                font.pixelSize: root.compact ? 20 : 25
                font.weight: Font.DemiBold
                wrapMode: Text.WordWrap
            }
            ToolButton {
                id: closeButton
                objectName: "closeAuthenticationButton"
                Layout.preferredWidth: 36
                Layout.preferredHeight: 36
                padding: 7
                Accessible.name: "Close authentication"
                onClicked: root.closeRequested()
                contentItem: RoomIcon { kind: "close"; strokeColor: "#d5e5ff" }
                background: Rectangle {
                    radius: 9
                    color: closeButton.hovered ? "#36517f" : "#223656"
                    border.color: closeButton.visualFocus ? "#bad3ff" : "#405c88"
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 16
            gradient: Gradient {
                GradientStop { position: 0; color: "#edf4ff" }
                GradientStop { position: 1; color: "#f7f9fd" }
            }

            ScrollView {
                id: page
                anchors.fill: parent
                padding: root.compact ? 13 : 22
                contentWidth: availableWidth
                clip: true
                ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

                GridLayout {
                    width: page.availableWidth
                    columns: !room.pairingSupported && width >= 680 ? 2 : 1
                    rowSpacing: 14
                    columnSpacing: 14

                    AuthCard {
                        visible: !room.pairingSupported
                        heading: "Zoom account"
                        status: root.browserPending ? "Awaiting browser sign-in" : room.oauthAuthorized ? "Authorized" : "Sign-in required"
                        ready: room.oauthAuthorized && !root.browserPending

                        Copy { text: "Authorize this device in your browser to request recording permission for participant video." }
                        AuthField {
                            id: oauthClientIdInput
                            objectName: "oauthClientIdInput"
                            placeholderText: "Zoom Public Client ID"
                            visible: !room.oauthCredentialsStored
                        }
                        Copy {
                            visible: !room.oauthCredentialsStored
                            text: "Use a Public Client ID with PKCE and the local recording token read scope. Register http://127.0.0.1/callback in the Zoom OAuth allow list."
                            font.pixelSize: 12
                        }
                        AccountAction {
                            objectName: "saveOAuthCredentialsButton"
                            text: "Save Public Client ID"
                            primary: true
                            visible: !room.oauthCredentialsStored
                            enabled: oauthClientIdInput.text.trim().length > 0
                            onClicked: {
                                if (room.saveOAuthCredentials(oauthClientIdInput.text))
                                    oauthClientIdInput.clear()
                            }
                        }
                        Copy { text: room.oauthStatus; visible: text.length > 0 }
                        AccountAction {
                            objectName: "authorizeOAuthButton"
                            text: room.oauthAuthorized ? "Reauthorize with Zoom" : "Authorize with Zoom"
                            primary: true
                            visible: room.oauthCredentialsStored && !root.browserPending
                            onClicked: room.startOAuthAuthorization()
                        }
                        Text {
                            objectName: "oauthVerificationLink"
                            Layout.fillWidth: true
                            visible: root.browserPending
                            wrapMode: Text.WrapAnywhere
                            textFormat: Text.RichText
                            linkColor: root.blue
                            text: "<a href=\"" + room.oauthVerificationUrl.replace(/&/g, "&amp;").replace(/\"/g, "&quot;")
                                  + "\">Reopen Zoom sign-in in your browser</a>"
                            font.pixelSize: 14
                            onLinkActivated: function(link) { browserLauncher.openUrl(link) }
                        }
                        AccountAction {
                            objectName: "removeOAuthCredentialsButton"
                            text: "Remove Zoom authorization"
                            visible: room.oauthCredentialsStored
                            onClicked: room.clearOAuthCredentials()
                        }
                    }

                    AuthCard {
                        visible: !room.pairingSupported
                        heading: "Meeting SDK credentials"
                        status: root.connected ? "SDK connected" : root.connecting ? "Authenticating"
                                : room.zrcStatus === "ERROR" ? "Authentication error"
                                : room.meetingSdkCredentialsStored ? "Credentials saved" : "Credentials not saved"
                        ready: root.connected

                        Copy {
                            text: room.meetingSdkCredentialsStored
                                  ? "Bigbuddi uses these credentials to authenticate when no Public Client ID is configured."
                                  : "These credentials are an alternative to a Public Client ID. Ubuntu Keyring stores the Client Secret."
                        }
                        AuthField {
                            id: clientIdInput
                            objectName: "meetingSdkClientIdInput"
                            placeholderText: "Meeting SDK Client ID"
                            visible: !room.meetingSdkCredentialsStored
                        }
                        AuthField {
                            id: clientSecretInput
                            objectName: "meetingSdkClientSecretInput"
                            placeholderText: "Meeting SDK Client Secret"
                            visible: !room.meetingSdkCredentialsStored
                            echoMode: TextInput.Password
                            inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhSensitiveData
                        }
                        AccountAction {
                            objectName: "saveMeetingSdkCredentialsButton"
                            text: "Save SDK credentials"
                            primary: true
                            visible: !room.meetingSdkCredentialsStored
                            enabled: clientIdInput.text.trim().length > 0 && clientSecretInput.text.length > 0
                            onClicked: {
                                if (room.saveMeetingSdkCredentials(clientIdInput.text, clientSecretInput.text)) {
                                    clientIdInput.clear()
                                    clientSecretInput.clear()
                                }
                            }
                        }
                        Copy { text: room.meetingSdkCredentialStatus; visible: text.length > 0 }
                        AccountAction {
                            objectName: "removeMeetingSdkCredentialsButton"
                            text: "Remove stored SDK credentials"
                            visible: room.meetingSdkCredentialsStored
                            onClicked: room.clearMeetingSdkCredentials()
                        }
                    }

                    AuthCard {
                        visible: room.pairingSupported
                        heading: root.connected ? room.zrcPairedRoomName : "Activation code"
                        status: root.connected ? "Paired" : root.connecting ? "Connecting" : "Pairing required"
                        ready: root.connected

                        Copy {
                            text: root.connected ? "Paired via the Zoom Rooms Controller SDK."
                                                 : "Enter the 16-character activation code from the Zoom Admin Portal."
                        }
                        AuthField {
                            id: codeInput
                            placeholderText: "XXXX-XXXX-XXXX-XXXX"
                            visible: !root.connected
                            font.family: "monospace"
                            maximumLength: 19
                            onTextChanged: {
                                const groups = text.replace(/-/g, "").toUpperCase().slice(0, 16).match(/.{1,4}/g)
                                const formatted = groups ? groups.join("-") : ""
                                if (text !== formatted)
                                    text = formatted
                            }
                        }
                        AccountAction {
                            text: root.connecting ? "Connecting to Zoom" : "Pair with Zoom Room"
                            primary: true
                            visible: !root.connected
                            enabled: codeInput.text.length >= 14 && !root.connecting
                            onClicked: room.pairWithActivationCode(codeInput.text)
                        }
                        AccountAction {
                            text: "Start instant meeting"
                            primary: true
                            visible: root.connected
                            onClicked: room.startInstantMeeting()
                        }
                        AccountAction {
                            text: "Unpair"
                            visible: root.connected
                            onClicked: room.unpairRoom()
                        }
                    }
                }
            }
        }
    }
}
