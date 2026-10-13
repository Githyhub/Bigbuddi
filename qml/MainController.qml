import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "components"

/**
 * MainController.qml
 *
 * Screen 2: Desk Controller Touchscreen Interface (e.g. Neat Pad / Poly TC8 style).
 *
 * Design Architecture:
 * - Outside meeting: Shows custom wallpaper background, top navigation header with room identity,
 *   navigation tabs (Direct Dial, SDK Status, Settings, Diagnostics), and window controls.
 * - In meeting: Seamlessly switches to the full-screen Neat Pad meeting controls (MeetingControls.qml).
 * - Live Diagnostics & Failure Alerting:
 *   Whenever a backend subsystem fails (Zoom SDK auth, meeting rejection, Crestron CSAPI issue),
 *   an animated notification toast slides in automatically, allowing the operator to view the
 *   exact failure trace with a single tap. The DebugTerminal overlay can also be toggled anytime.
 */
Rectangle {
    id: root
    anchors.fill: parent
    color: room.inMeeting ? "#FFFFFF" : BrandTheme.midnightBlue

    // Wallpaper Background (only shown when idle / outside meeting)
    Image {
        id: bgImage
        anchors.fill: parent
        source: room.backgroundImage
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        opacity: 0.85
        visible: !room.inMeeting
    }

    Rectangle {
        anchors.fill: parent
        color: Qt.rgba(0, 5/255, 61/255, 0.50)
        visible: !room.inMeeting
    }

    property string currentTab: "dial"

    // ========================================================================
    // 1. TOP NAVIGATION HEADER (Only visible outside meeting)
    // ========================================================================
    Rectangle {
        id: header
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 72
        color: Qt.rgba(0, 5/255, 61/255, 0.7)
        border.color: BrandTheme.borderSlate
        border.width: 1
        visible: !room.inMeeting
        z: 10

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 24
            anchors.rightMargin: 24
            spacing: 16

            // Room Identity
            RowLayout {
                spacing: 12
                Rectangle {
                    width: 40
                    height: 40
                    radius: 12
                    color: Qt.rgba(11/255, 92/255, 255/255, 0.15)
                    border.color: Qt.rgba(11/255, 92/255, 255/255, 0.3)
                    Text { anchors.centerIn: parent; text: "🖥"; font.pixelSize: 18 }
                }
                ColumnLayout {
                    spacing: 1
                    Text {
                        text: room.roomName
                        color: BrandTheme.textPrimary
                        font.pixelSize: 16
                        font.bold: true
                    }
                    Text {
                        text: "Screen 2 • Desk Controller"
                        color: BrandTheme.zoomBlue
                        font.pixelSize: 11
                        font.bold: true
                    }
                }
            }

            Item { Layout.fillWidth: true }

            // Navigation Tabs (Direct Dial, Pairing/SDK, Settings, Terminal)
            Rectangle {
                visible: !room.inMeeting
                height: 48
                radius: 14
                color: BrandTheme.cardBg
                border.color: BrandTheme.borderSlate
                width: tabRow.width + 12

                RowLayout {
                    id: tabRow
                    anchors.centerIn: parent
                    spacing: 6

                    Repeater {
                        model: [
                            { id: "dial", label: "📞 Direct Dial" },
                            { id: "pair", label: room.pairingSupported ? "⚡ ZRC Pairing" : "⚡ SDK Status" },
                            { id: "settings", label: "⚙️ Settings" },
                            { id: "terminal", label: "📟 Terminal" + (room.hasBackendError ? " 🔴" : "") }
                        ]

                        Button {
                            id: tabBtn
                            implicitHeight: 38
                            implicitWidth: 120
                            text: modelData.label
                            font.bold: true
                            font.pixelSize: 12

                            contentItem: Text {
                                text: tabBtn.text
                                font: tabBtn.font
                                color: root.currentTab === modelData.id ? "#FFFFFF" : BrandTheme.textSecondary
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }

                            background: Rectangle {
                                radius: 10
                                color: root.currentTab === modelData.id ? BrandTheme.zoomBlue : "transparent"
                            }

                            onClicked: root.currentTab = modelData.id
                        }
                    }
                }
            }

            Item { Layout.fillWidth: true }

            // Quick Diagnostics Terminal Header Toggle Button
            Button {
                id: termBtn
                implicitHeight: 38
                implicitWidth: room.hasBackendError ? 130 : 42
                text: room.hasBackendError ? "⚠️ " + room.errorCount + " Errors" : ">_"
                font.bold: true
                font.pixelSize: room.hasBackendError ? 12 : 14

                contentItem: Text {
                    text: termBtn.text
                    font: termBtn.font
                    color: room.hasBackendError ? "#FF8A80" : BrandTheme.textSecondary
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }

                background: Rectangle {
                    radius: 10
                    color: room.hasBackendError ? Qt.rgba(255/255, 82/255, 82/255, 0.20) : (termBtn.hovered ? BrandTheme.borderSlate : BrandTheme.darkSlate)
                    border.color: room.hasBackendError ? "#FF5252" : BrandTheme.borderSlate
                    border.width: 1
                }

                onClicked: room.toggleDebugTerminal()
            }

            // Window Minimize Button
            Button {
                id: minBtn
                text: "—"
                font.bold: true
                font.pixelSize: 16
                contentItem: Text {
                    text: minBtn.text
                    font: minBtn.font
                    color: BrandTheme.textSecondary
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                background: Rectangle {
                    implicitWidth: 36
                    implicitHeight: 36
                    radius: 8
                    color: minBtn.hovered ? BrandTheme.borderSlate : BrandTheme.darkSlate
                    border.color: BrandTheme.borderSlate
                }
                onClicked: room.minimizeWindow("monitor")
            }
        }
    }

    // ========================================================================
    // 2. MAIN CONTENT STACK
    // ========================================================================
    Item {
        anchors.top: room.inMeeting ? parent.top : header.bottom
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right

        // In-Meeting Controller (Full-Screen Neat Pad Controller)
        MeetingControls {
            anchors.fill: parent
            visible: room.inMeeting
        }

        // Idle Direct Dial View
        DialPad {
            anchors.fill: parent
            visible: !room.inMeeting && root.currentTab === "dial"
        }

        // Idle Pairing / SDK Status View
        PairingView {
            anchors.fill: parent
            visible: !room.inMeeting && root.currentTab === "pair"
        }

        // Idle Settings View
        SettingsView {
            anchors.fill: parent
            visible: !room.inMeeting && root.currentTab === "settings"
        }

        // Dedicated Diagnostics Terminal View (Tab Mode)
        DebugTerminal {
            anchors.fill: parent
            anchors.margins: 20
            visible: !room.inMeeting && root.currentTab === "terminal"
        }
    }

    // ========================================================================
    // 3. SLIDE-DOWN BACKEND FAILURE TOAST
    // Automatically notifies user when an SDK or backend error happens
    // ========================================================================
    Rectangle {
        id: errorNotificationToast
        anchors.top: parent.top
        anchors.topMargin: (room.hasBackendError && !room.debugTerminalVisible && root.currentTab !== "terminal") ? 16 : -100
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.min(680, parent.width - 32)
        height: 52
        radius: 14
        color: Qt.rgba(40/255, 10/255, 15/255, 0.95)
        border.color: "#FF5252"
        border.width: 1.5
        z: 90
        visible: anchors.topMargin > -80

        Behavior on anchors.topMargin {
            NumberAnimation { duration: 180; easing.type: Easing.OutCubic }
        }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 16
            anchors.rightMargin: 12
            spacing: 12

            Text { text: "⚠️"; font.pixelSize: 18 }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 1

                Text {
                    text: "Backend Warning / Error Detected"
                    color: "#FF8A80"
                    font.pixelSize: 12
                    font.bold: true
                }
                Text {
                    Layout.fillWidth: true
                    text: room.lastErrorMessage.length > 0 ? room.lastErrorMessage : "An unexpected issue was logged by the Zoom backend subsystem."
                    color: "#FFFFFF"
                    font.pixelSize: 11
                    elide: Text.ElideRight
                    maximumLineCount: 1
                }
            }

            // View in Terminal button
            Button {
                id: viewLogBtn
                implicitHeight: 32
                text: "Open Terminal >_"
                font.pixelSize: 11
                font.bold: true

                contentItem: Text {
                    text: viewLogBtn.text
                    font: viewLogBtn.font
                    color: "#FFFFFF"
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }

                background: Rectangle {
                    radius: 8
                    color: "#D32F2F"
                }

                onClicked: room.setDebugTerminalVisible(true)
            }

            // Dismiss button
            Button {
                implicitWidth: 28
                implicitHeight: 28
                text: "✕"
                font.pixelSize: 12

                contentItem: Text {
                    text: parent.text
                    color: BrandTheme.textSecondary
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }

                background: Rectangle {
                    radius: 14
                    color: parent.hovered ? BrandTheme.borderSlate : "transparent"
                }

                onClicked: room.dismissError()
            }
        }
    }

    // ========================================================================
    // 4. FLOATING / MODAL DEBUG TERMINAL OVERLAY
    // Accessible anywhere (even during an active meeting) by toggling terminal
}
