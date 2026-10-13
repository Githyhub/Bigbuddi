import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

/**
 * DialPad.qml
 *
 * Touchscreen Direct Dial & Conference Keypad Component.
 *
 * Design & Architecture Notes:
 * In a conference room environment (running on a dedicated Neat Pad or Jetson touchscreen),
 * users need an effortless, tactile dial pad to punch in meeting numbers.
 *
 * Key fixes & improvements made here:
 * 1. Removal of rigid Qt `inputMask`:
 *    Previously, `inputMask: "999 9999 9999; "` prevented `insert()` calls from keypad buttons,
 *    corrupted backspaces, and broke 9-digit or 10-digit meeting IDs. We now use a reactive
 *    digit accumulator (`rawMeetingId`) with a dynamic formatter that looks great regardless
 *    of meeting ID length (9, 10, or 11 digits).
 * 2. Reliable Active Field Switching:
 *    Tapping anywhere on the Meeting ID or Passcode card, or tapping the explicit selector pills,
 *    switches `activeField` immediately with glowing visual focus feedback.
 * 3. Tactile Conference Keypad:
 *    Numbers 0-9 feed directly into the active field. A dedicated Backspace button (`⌫`) on
 *    the bottom-right allows deleting single digits without wiping the whole form.
 * 4. Hybrid Input Support:
 *    Fully supports both on-screen touchscreen taps and physical USB/Bluetooth keyboard strokes
 *    (0-9, Backspace, Tab to switch fields, Enter to join).
 * 5. Password Visibility Toggle:
 *    Allows conference room users to verify password characters using the eye button (👁).
 * 6. Live Error Feedback:
 *    Validates input and logs warnings directly to RoomEngine so any failure appears in the
 *    diagnostics terminal immediately.
 */
FocusScope {
    id: root
    focus: true

    // State management for raw input strings
    property string rawMeetingId: ""
    property string rawPasscode: ""
    property string activeField: "meeting" // "meeting" or "passcode"
    property bool showPassword: false
    property string statusMessage: ""
    property bool statusIsError: false

    Connections {
        target: room
        function onInMeetingChanged() {
            if (room.inMeeting) {
                root.statusMessage = "Connected to meeting."
                root.statusIsError = false
            }
        }
        function onLastErrorMessageChanged() {
            if (room.hasBackendError && !room.inMeeting) {
                root.statusMessage = room.lastErrorMessage
                root.statusIsError = true
            }
        }
    }

    // Format raw digits into a readable meeting number (e.g. 123 4567 8901)
    function formatMeetingId(digits) {
        if (!digits || digits.length === 0) return ""
        var d = digits.replace(/\D/g, "")
        if (d.length <= 3) {
            return d
        } else if (d.length <= 7) {
            return d.substring(0, 3) + " " + d.substring(3)
        } else if (d.length <= 10) {
            return d.substring(0, 3) + " " + d.substring(3, 6) + " " + d.substring(6)
        } else {
            return d.substring(0, 3) + " " + d.substring(3, 7) + " " + d.substring(7, 11)
        }
    }

    // Append a character to the currently selected input (strictly numbers only)
    function appendChar(ch) {
        statusMessage = ""
        if (ch < "0" || ch > "9") {
            return
        }
        if (activeField === "meeting") {
            if (rawMeetingId.length < 11) {
                rawMeetingId += ch
            }
        } else {
            if (rawPasscode.length < 16) {
                rawPasscode += ch
            }
        }
    }

    // Delete the last character of the active field
    function backspace() {
        statusMessage = ""
        if (activeField === "meeting") {
            if (rawMeetingId.length > 0) {
                rawMeetingId = rawMeetingId.substring(0, rawMeetingId.length - 1)
            }
        } else {
            if (rawPasscode.length > 0) {
                rawPasscode = rawPasscode.substring(0, rawPasscode.length - 1)
            }
        }
    }

    // Clear all fields
    function clearAll() {
        rawMeetingId = ""
        rawPasscode = ""
        statusMessage = ""
        statusIsError = false
        activeField = "meeting"
    }

    // Submit meeting join
    function handleJoin() {
        var cleanId = rawMeetingId.replace(/\D/g, "")
        if (cleanId.length < 9) {
            statusMessage = "Please enter a valid 9 to 11-digit Meeting ID"
            statusIsError = true
            room.addLog("WARN", "Join Meeting rejected: Meeting ID must be at least 9 digits (got " + cleanId.length + " digits)")
            return
        }

        statusMessage = "Connecting to Zoom meeting…"
        statusIsError = false
        room.addLog("INFO", "Joining Zoom Meeting: " + formatMeetingId(cleanId) + (rawPasscode.length > 0 ? " (with passcode)" : ""))

        var success = room.joinMeeting(cleanId, rawPasscode)
        if (success) {
            clearAll()
        } else {
            statusMessage = "Failed to initiate meeting join. Check diagnostics terminal."
            statusIsError = true
        }
    }

    // Handle physical keyboard input (strictly numbers only)
    Keys.onPressed: (event) => {
        var keyText = event.text
        if (keyText >= "0" && keyText <= "9" && keyText.length === 1) {
            appendChar(keyText)
            event.accepted = true
        } else if (event.key >= Qt.Key_0 && event.key <= Qt.Key_9) {
            appendChar(String.fromCharCode(event.key))
            event.accepted = true
        } else if (event.key >= Qt.Key_Numpad0 && event.key <= Qt.Key_Numpad9) {
            appendChar(String.fromCharCode(Qt.Key_0 + (event.key - Qt.Key_Numpad0)))
            event.accepted = true
        } else if (event.key === Qt.Key_Backspace) {
            backspace()
            event.accepted = true
        } else if (event.key === Qt.Key_Tab) {
            activeField = (activeField === "meeting" ? "passcode" : "meeting")
            event.accepted = true
        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            handleJoin()
            event.accepted = true
        } else if (event.key === Qt.Key_Escape) {
            clearAll()
            event.accepted = true
        } else {
            event.accepted = true
        }
    }

    onVisibleChanged: {
        if (visible) {
            root.forceActiveFocus()
        }
    }

    ColumnLayout {
        anchors.centerIn: parent
        width: 380
        spacing: 14

        // ====================================================================
        // 1. ACTIVE FIELD SELECTOR PILLS
        // ====================================================================
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Button {
                id: meetingTabBtn
                Layout.fillWidth: true
                implicitHeight: 34
                text: "🆔 Meeting ID" + (root.rawMeetingId.length > 0 ? " (" + root.rawMeetingId.length + ")" : "")
                font.bold: true
                font.pixelSize: 12

                contentItem: Text {
                    text: meetingTabBtn.text
                    font: meetingTabBtn.font
                    color: root.activeField === "meeting" ? "#FFFFFF" : BrandTheme.textSecondary
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }

                background: Rectangle {
                    radius: 8
                    color: root.activeField === "meeting" ? BrandTheme.zoomBlue : BrandTheme.cardBg
                    border.color: root.activeField === "meeting" ? BrandTheme.zoomBlue : BrandTheme.borderSlate
                    border.width: 1
                }

                onClicked: {
                    root.activeField = "meeting"
                    root.forceActiveFocus()
                }
            }

            Button {
                id: passcodeTabBtn
                Layout.fillWidth: true
                implicitHeight: 34
                text: "🔑 Passcode" + (root.rawPasscode.length > 0 ? " (Set)" : "")
                font.bold: true
                font.pixelSize: 12

                contentItem: Text {
                    text: passcodeTabBtn.text
                    font: passcodeTabBtn.font
                    color: root.activeField === "passcode" ? "#FFFFFF" : BrandTheme.textSecondary
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }

                background: Rectangle {
                    radius: 8
                    color: root.activeField === "passcode" ? BrandTheme.zoomBlue : BrandTheme.cardBg
                    border.color: root.activeField === "passcode" ? BrandTheme.zoomBlue : BrandTheme.borderSlate
                    border.width: 1
                }

                onClicked: {
                    root.activeField = "passcode"
                    root.forceActiveFocus()
                }
            }
        }

        // ====================================================================
        // 2. MEETING ID INPUT CARD
        // ====================================================================
        Rectangle {
            id: meetingIdCard
            Layout.fillWidth: true
            height: 64
            radius: 14
            color: root.activeField === "meeting" ? Qt.rgba(11/255, 92/255, 255/255, 0.12) : BrandTheme.cardBg
            border.color: root.activeField === "meeting" ? BrandTheme.zoomBlue : BrandTheme.borderSlate
            border.width: root.activeField === "meeting" ? 2 : 1

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: {
                    root.activeField = "meeting"
                    root.forceActiveFocus()
                }
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                spacing: 12

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2

                    Text {
                        text: "MEETING ID"
                        color: root.activeField === "meeting" ? BrandTheme.zoomBlue : BrandTheme.textMuted
                        font.pixelSize: 10
                        font.bold: true
                        font.letterSpacing: 1
                    }

                    Text {
                        id: meetingIdDisplay
                        Layout.fillWidth: true
                        text: root.rawMeetingId.length > 0
                              ? root.formatMeetingId(root.rawMeetingId)
                              : "123 4567 8901"
                        color: root.rawMeetingId.length > 0 ? BrandTheme.textPrimary : BrandTheme.textMuted
                        font.pixelSize: 22
                        font.bold: true
                        font.family: "Monospace, 'Segoe UI', Roboto, sans-serif"
                        clip: true
                    }
                }

                // Clear button inside meeting ID card
                Button {
                    implicitWidth: 28
                    implicitHeight: 28
                    visible: root.rawMeetingId.length > 0
                    text: "✕"
                    font.pixelSize: 12

                    contentItem: Text {
                        text: parent.text
                        color: BrandTheme.textMuted
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }

                    background: Rectangle {
                        radius: 14
                        color: parent.hovered ? BrandTheme.darkSlate : "transparent"
                    }

                    onClicked: {
                        root.rawMeetingId = ""
                        root.activeField = "meeting"
                    }
                }
            }
        }

        // ====================================================================
        // 3. PASSCODE INPUT CARD
        // ====================================================================
        Rectangle {
            id: passcodeCard
            Layout.fillWidth: true
            height: 52
            radius: 12
            color: root.activeField === "passcode" ? Qt.rgba(11/255, 92/255, 255/255, 0.12) : BrandTheme.cardBg
            border.color: root.activeField === "passcode" ? BrandTheme.zoomBlue : BrandTheme.borderSlate
            border.width: root.activeField === "passcode" ? 2 : 1

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: {
                    root.activeField = "passcode"
                    root.forceActiveFocus()
                }
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                spacing: 12

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 1

                    Text {
                        text: "PASSCODE (NUMBERS ONLY)"
                        color: root.activeField === "passcode" ? BrandTheme.zoomBlue : BrandTheme.textMuted
                        font.pixelSize: 9
                        font.bold: true
                        font.letterSpacing: 1
                    }

                    Text {
                        id: passcodeDisplay
                        Layout.fillWidth: true
                        text: {
                            if (root.rawPasscode.length === 0) {
                                return "Optional numeric passcode…"
                            }
                            if (root.showPassword) {
                                return root.rawPasscode
                            }
                            return "•".repeat(root.rawPasscode.length)
                        }
                        color: root.rawPasscode.length > 0 ? BrandTheme.textPrimary : BrandTheme.textMuted
                        font.pixelSize: root.showPassword ? 16 : 20
                        font.bold: true
                        font.family: root.showPassword ? "Monospace, monospace" : "inherit"
                        clip: true
                    }
                }

                // Show / Hide Password Eye Toggle
                Button {
                    implicitWidth: 32
                    implicitHeight: 32
                    visible: root.rawPasscode.length > 0
                    text: root.showPassword ? "🔒" : "👁"
                    font.pixelSize: 14

                    contentItem: Text {
                        text: parent.text
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }

                    background: Rectangle {
                        radius: 8
                        color: parent.hovered ? BrandTheme.darkSlate : "transparent"
                    }

                    onClicked: root.showPassword = !root.showPassword
                }

                // Clear button inside passcode card
                Button {
                    implicitWidth: 28
                    implicitHeight: 28
                    visible: root.rawPasscode.length > 0
                    text: "✕"
                    font.pixelSize: 12

                    contentItem: Text {
                        text: parent.text
                        color: BrandTheme.textMuted
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }

                    background: Rectangle {
                        radius: 14
                        color: parent.hovered ? BrandTheme.darkSlate : "transparent"
                    }

                    onClicked: {
                        root.rawPasscode = ""
                        root.activeField = "passcode"
                    }
                }
            }
        }

        // Feedback / Validation Banner
        Rectangle {
            Layout.fillWidth: true
            height: 30
            radius: 8
            visible: root.statusMessage.length > 0
            color: root.statusIsError ? Qt.rgba(255/255, 82/255, 82/255, 0.20) : Qt.rgba(0, 200/255, 83/255, 0.20)
            border.color: root.statusIsError ? "#FF5252" : "#00E676"
            border.width: 1

            Text {
                anchors.centerIn: parent
                text: root.statusMessage
                color: root.statusIsError ? "#FF8A80" : "#B9F6CA"
                font.pixelSize: 11
                font.bold: true
            }
        }

        // ====================================================================
        // 4. TOUCHSCREEN KEYPAD GRID
        // ====================================================================
        GridLayout {
            Layout.fillWidth: true
            columns: 3
            rowSpacing: 10
            columnSpacing: 10

            Repeater {
                model: [
                    { key: "1", sub: "" },
                    { key: "2", sub: "ABC" },
                    { key: "3", sub: "DEF" },
                    { key: "4", sub: "GHI" },
                    { key: "5", sub: "JKL" },
                    { key: "6", sub: "MNO" },
                    { key: "7", sub: "PQRS" },
                    { key: "8", sub: "TUV" },
                    { key: "9", sub: "WXYZ" },
                    { key: "C", sub: "CLR" },
                    { key: "0", sub: "" },
                    { key: "⌫", sub: "DEL" }
                ]

                Button {
                    id: keyBtn
                    Layout.fillWidth: true
                    implicitHeight: 58
                    focusPolicy: Qt.NoFocus

                    scale: keyBtn.down ? 0.94 : (keyBtn.hovered ? 1.02 : 1.0)
                    Behavior on scale { NumberAnimation { duration: 50; easing.type: Easing.OutQuad } }

                    contentItem: Column {
                        anchors.centerIn: parent
                        spacing: 1

                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: modelData.key
                            font.pixelSize: modelData.key === "⌫" || modelData.key === "C" ? 20 : 22
                            font.bold: true
                            color: modelData.key === "⌫" ? "#FF8A80" : (modelData.key === "C" ? BrandTheme.amber : BrandTheme.textPrimary)
                        }

                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: modelData.sub
                            font.pixelSize: 8
                            color: BrandTheme.textMuted
                            visible: modelData.sub.length > 0
                        }
                    }

                    background: Rectangle {
                        radius: 12
                        color: {
                            if (keyBtn.down) return BrandTheme.borderSlate
                            if (keyBtn.hovered) return BrandTheme.darkSlate
                            return BrandTheme.cardBg
                        }
                        border.color: keyBtn.down ? BrandTheme.zoomBlue : BrandTheme.borderSlate
                        border.width: 1
                    }

                    onClicked: {
                        if (modelData.key === "⌫") {
                            root.backspace()
                        } else if (modelData.key === "C") {
                            if (root.activeField === "meeting") {
                                root.rawMeetingId = ""
                            } else {
                                root.rawPasscode = ""
                            }
                        } else {
                            root.appendChar(modelData.key)
                        }
                        root.forceActiveFocus()
                    }
                }
            }
        }

        // ====================================================================
        // 5. ACTION BUTTONS (CLEAR & JOIN)
        // ====================================================================
        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            Button {
                id: clearBtn
                Layout.preferredWidth: 100
                implicitHeight: 52
                text: "Clear All"
                font.bold: true
                font.pixelSize: 13

                contentItem: Text {
                    text: clearBtn.text
                    font: clearBtn.font
                    color: BrandTheme.textSecondary
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }

                background: Rectangle {
                    radius: 12
                    color: clearBtn.hovered ? BrandTheme.borderSlate : BrandTheme.darkSlate
                    border.color: BrandTheme.borderSlate
                }

                onClicked: {
                    root.clearAll()
                    root.forceActiveFocus()
                }
            }

            Button {
                id: joinBtn
                Layout.fillWidth: true
                implicitHeight: 52
                text: "Join Meeting 🚀"
                font.bold: true
                font.pixelSize: 15

                contentItem: Text {
                    text: joinBtn.text
                    font: joinBtn.font
                    color: "#FFFFFF"
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }

                background: Rectangle {
                    radius: 12
                    color: joinBtn.down ? BrandTheme.electricViolet : BrandTheme.zoomBlue
                }

                onClicked: root.handleJoin()
            }
        }

        // ====================================================================
        // 6. INSTANT MEETING QUICK ACTION
        // ====================================================================
        Button {
            id: instantBtn
            Layout.fillWidth: true
            implicitHeight: 46
            text: "⚡ Start Instant Meeting"
            font.bold: true
            font.pixelSize: 14

            contentItem: Text {
                text: instantBtn.text
                font: instantBtn.font
                color: BrandTheme.textPrimary
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }

            background: Rectangle {
                radius: 12
                color: instantBtn.down ? BrandTheme.borderSlate : BrandTheme.cardBg
                border.color: BrandTheme.zoomBlue
                border.width: 1
            }

            onClicked: room.startInstantMeeting()
        }
    }
}
