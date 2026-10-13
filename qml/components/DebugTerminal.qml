import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

/**
 * DebugTerminal.qml
 *
 * An interactive, live backend diagnostics terminal and log console for OpenRoom.
 * 
 * Why this exists:
 * In appliance / embedded environments (such as NVIDIA Jetson or dedicated meeting
 * room touchscreens), standard terminal output is often hidden behind full-screen
 * kiosk windows or running headless over serial/SSH. This component brings full
 * visibility into backend Zoom SDK states, authentication handshakes, Crestron/Extron
 * CSAPI commands, and network status right to the touch controller surface.
 *
 * Key features:
 * - Real-time streaming log messages from Qt C++ (via RoomEngine::appendLog).
 * - Automatic failure detection: errors are prominently highlighted in crimson red.
 * - Severity filters: All, Errors Only, Warnings, Info.
 * - Search filter: type any keyword (e.g. "auth", "jwt", "socket") to filter logs.
 * - Diagnostic actions: Simulate error, test speaker tone, manual log dispatch.
 */
Rectangle {
    id: root
    color: Qt.rgba(10/255, 15/255, 29/255, 0.96)
    border.color: room.hasBackendError ? "#FF5252" : BrandTheme.borderSlate
    border.width: room.hasBackendError ? 2 : 1
    radius: 16
    clip: true

    property string currentFilter: "ALL" // "ALL", "ERROR", "WARN", "INFO"
    property string searchQuery: ""
    property bool autoScroll: true

    // Count error and warning logs
    readonly property int totalErrors: {
        var count = 0
        for (var i = 0; i < room.logEntries.length; i++) {
            if (room.logEntries[i].isError) count++
        }
        return count
    }

    readonly property int totalWarnings: {
        var count = 0
        for (var i = 0; i < room.logEntries.length; i++) {
            if (room.logEntries[i].isWarning) count++
        }
        return count
    }

    // Filtered logs model
    readonly property var filteredLogs: {
        var list = room.logEntries || []
        var result = []
        var query = searchQuery.trim().toLowerCase()

        for (var i = 0; i < list.length; i++) {
            var item = list[i]
            if (currentFilter === "ERROR" && !item.isError) continue
            if (currentFilter === "WARN" && !item.isWarning) continue
            if (currentFilter === "INFO" && (item.isError || item.isWarning)) continue

            if (query.length > 0) {
                var msg = (item.message || "").toLowerCase()
                var lvl = (item.level || "").toLowerCase()
                if (msg.indexOf(query) === -1 && lvl.indexOf(query) === -1) continue
            }
            result.push(item)
        }
        return result
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        // ====================================================================
        // 1. TERMINAL HEADER BAR
        // ====================================================================
        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            // Terminal Title with icon
            RowLayout {
                spacing: 8
                Rectangle {
                    width: 32
                    height: 32
                    radius: 8
                    color: room.hasBackendError ? Qt.rgba(255/255, 82/255, 82/255, 0.2) : Qt.rgba(11/255, 92/255, 255/255, 0.2)
                    border.color: room.hasBackendError ? "#FF5252" : BrandTheme.zoomBlue
                    border.width: 1

                    Text {
                        anchors.centerIn: parent
                        text: ">_"
                        color: room.hasBackendError ? "#FF5252" : "#60A5FA"
                        font.pixelSize: 14
                        font.bold: true
                        font.family: "Consolas, 'Cascadia Code', monospace"
                    }
                }

                ColumnLayout {
                    spacing: 1
                    Text {
                        text: "Backend Diagnostics Console"
                        color: BrandTheme.textPrimary
                        font.pixelSize: 16
                        font.bold: true
                    }
                    Text {
                        text: "Zoom SDK & Appliance Subsystem Log Stream"
                        color: BrandTheme.textSecondary
                        font.pixelSize: 11
                    }
                }
            }

            Item { Layout.fillWidth: true }

            // Health Status Indicator Pill
            Rectangle {
                height: 28
                radius: 14
                width: statusRow.width + 16
                color: room.hasBackendError ? Qt.rgba(255/255, 82/255, 82/255, 0.20) : Qt.rgba(0, 200/255, 83/255, 0.20)
                border.color: room.hasBackendError ? "#FF5252" : "#00E676"
                border.width: 1

                RowLayout {
                    id: statusRow
                    anchors.centerIn: parent
                    spacing: 6

                    Rectangle {
                        width: 8
                        height: 8
                        radius: 4
                        color: room.hasBackendError ? "#FF5252" : "#00E676"

                        SequentialAnimation on opacity {
                            running: room.hasBackendError && terminalRoot.visible
                            loops: Animation.Infinite
                            OpacityAnimator { to: 0.3; duration: 500 }
                            OpacityAnimator { to: 1.0; duration: 500 }
                        }
                    }

                    Text {
                        text: room.hasBackendError
                              ? "Failures Reported (" + root.totalErrors + ")"
                              : "All Subsystems Nominal"
                        color: room.hasBackendError ? "#FF8A80" : "#B9F6CA"
                        font.pixelSize: 11
                        font.bold: true
                    }
                }
            }

            // Close button
            Button {
                id: closeBtn
                implicitWidth: 32
                implicitHeight: 32
                text: "✕"
                font.bold: true
                font.pixelSize: 14

                contentItem: Text {
                    text: closeBtn.text
                    font: closeBtn.font
                    color: BrandTheme.textSecondary
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }

                background: Rectangle {
                    radius: 8
                    color: closeBtn.hovered ? BrandTheme.borderSlate : "transparent"
                }

                onClicked: room.setDebugTerminalVisible(false)
            }
        }

        // ====================================================================
        // 2. FILTER & SEARCH CONTROLS
        // ====================================================================
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            // Filter Chips
            Repeater {
                model: [
                    { id: "ALL", label: "All (" + room.logEntries.length + ")" },
                    { id: "ERROR", label: "Errors (" + root.totalErrors + ") 🔴" },
                    { id: "WARN", label: "Warnings (" + root.totalWarnings + ") 🟠" },
                    { id: "INFO", label: "Info 🔵" }
                ]

                Button {
                    id: filterBtn
                    implicitHeight: 30
                    implicitWidth: 100
                    text: modelData.label
                    font.pixelSize: 11
                    font.bold: true

                    contentItem: Text {
                        text: filterBtn.text
                        font: filterBtn.font
                        color: root.currentFilter === modelData.id ? "#FFFFFF" : BrandTheme.textSecondary
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }

                    background: Rectangle {
                        radius: 8
                        color: root.currentFilter === modelData.id ? BrandTheme.zoomBlue : BrandTheme.darkSlate
                        border.color: root.currentFilter === modelData.id ? BrandTheme.zoomBlue : BrandTheme.borderSlate
                        border.width: 1
                    }

                    onClicked: root.currentFilter = modelData.id
                }
            }

            // Search Filter Box
            Rectangle {
                Layout.fillWidth: true
                height: 30
                radius: 8
                color: BrandTheme.darkSlate
                border.color: BrandTheme.borderSlate

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 8
                    anchors.rightMargin: 8
                    spacing: 6

                    Text { text: "🔍"; font.pixelSize: 11; color: BrandTheme.textMuted }

                    TextInput {
                        id: searchInput
                        Layout.fillWidth: true
                        verticalAlignment: TextInput.AlignVCenter
                        color: BrandTheme.textPrimary
                        font.pixelSize: 12
                        clip: true
                        onTextChanged: root.searchQuery = text

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: "Filter logs by keyword…"
                            color: BrandTheme.textMuted
                            font.pixelSize: 12
                            visible: searchInput.text.length === 0
                        }
                    }

                    Text {
                        text: "✕"
                        font.pixelSize: 12
                        color: BrandTheme.textMuted
                        visible: searchInput.text.length > 0
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: searchInput.text = ""
                        }
                    }
                }
            }

            // Auto-scroll toggle
            Button {
                id: autoScrollBtn
                implicitHeight: 30
                implicitWidth: 90
                text: root.autoScroll ? "⬇ Auto-scroll: ON" : "⏸ Auto-scroll: OFF"
                font.pixelSize: 11

                contentItem: Text {
                    text: autoScrollBtn.text
                    font: autoScrollBtn.font
                    color: root.autoScroll ? "#60A5FA" : BrandTheme.textMuted
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }

                background: Rectangle {
                    radius: 8
                    color: BrandTheme.darkSlate
                    border.color: BrandTheme.borderSlate
                }

                onClicked: root.autoScroll = !root.autoScroll
            }

            // Clear button
            Button {
                id: clearBtn
                implicitHeight: 30
                implicitWidth: 64
                text: "Clear"
                font.pixelSize: 11
                font.bold: true

                contentItem: Text {
                    text: clearBtn.text
                    font: clearBtn.font
                    color: BrandTheme.textSecondary
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }

                background: Rectangle {
                    radius: 8
                    color: BrandTheme.darkSlate
                    border.color: BrandTheme.borderSlate
                }

                onClicked: room.clearLogs()
            }
        }

        // ====================================================================
        // 3. LOG VIEWER CANVAS (MONOSPACE CONSOLE)
        // ====================================================================
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 10
            color: "#050811" // Deep terminal console backdrop
            border.color: "#1E2746"
            border.width: 1
            clip: true

            ListView {
                id: logListView
                anchors.fill: parent
                anchors.margins: 10
                spacing: 4
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: root.filteredLogs

                ScrollBar.vertical: ScrollBar {
                    active: true
                    policy: ScrollBar.AsNeeded
                }

                onCountChanged: {
                    if (root.autoScroll && count > 0) {
                        logListView.positionViewAtEnd()
                    }
                }

                delegate: Rectangle {
                    width: logListView.width - 12
                    height: lineRow.implicitHeight + 6
                    radius: 4
                    color: modelData.isError
                           ? Qt.rgba(255/255, 82/255, 82/255, 0.12)
                           : (modelData.isWarning ? Qt.rgba(255/255, 183/255, 77/255, 0.08) : "transparent")

                    RowLayout {
                        id: lineRow
                        anchors.fill: parent
                        anchors.leftMargin: 4
                        anchors.rightMargin: 4
                        spacing: 8

                        // Timestamp
                        Text {
                            text: modelData.timestamp || "--:--:--"
                            color: "#64748B"
                            font.pixelSize: 11
                            font.family: "Consolas, 'Cascadia Code', monospace"
                            Layout.alignment: Qt.AlignTop
                        }

                        // Severity Tag
                        Rectangle {
                            height: 18
                            implicitWidth: tagText.implicitWidth + 8
                            radius: 4
                            Layout.alignment: Qt.AlignTop
                            color: modelData.isError
                                   ? "#D32F2F"
                                   : (modelData.isWarning ? "#F57C00" : (modelData.level === "DEBUG" ? "#475569" : "#1976D2"))

                            Text {
                                id: tagText
                                anchors.centerIn: parent
                                text: modelData.level || "LOG"
                                color: "#FFFFFF"
                                font.pixelSize: 9
                                font.bold: true
                                font.family: "Consolas, 'Cascadia Code', monospace"
                            }
                        }

                        // Message Text
                        Text {
                            Layout.fillWidth: true
                            text: modelData.message || ""
                            color: modelData.isError
                                   ? "#FF8A80"
                                   : (modelData.isWarning ? "#FFE082" : (modelData.level === "DEBUG" ? "#94A3B8" : "#E2E8F0"))
                            font.pixelSize: 11
                            font.family: "Consolas, 'Cascadia Code', 'Ubuntu Mono', monospace"
                            wrapMode: Text.WrapAnywhere
                        }
                    }
                }

                // Empty state indicator
                Text {
                    anchors.centerIn: parent
                    visible: root.filteredLogs.length === 0
                    text: root.searchQuery.length > 0
                          ? "No log entries match \"" + root.searchQuery + "\""
                          : "No events recorded yet. Backend happenings and failures will stream here live."
                    color: BrandTheme.textMuted
                    font.pixelSize: 13
                    font.family: "Consolas, 'Cascadia Code', monospace"
                }
            }
        }

        // ====================================================================
        // 4. DIAGNOSTIC ACTION BAR & FAILURE TESTING
        // ====================================================================
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Text {
                text: "Quick Diagnostics:"
                color: BrandTheme.textSecondary
                font.pixelSize: 11
                font.bold: true
            }

            // Simulate Error button (vital for testing that the user can verify error capture!)
            Button {
                id: simErrorBtn
                implicitHeight: 28
                text: "⚡ Simulate Error"
                font.pixelSize: 11

                contentItem: Text {
                    text: simErrorBtn.text
                    font: simErrorBtn.font
                    color: "#FF8A80"
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }

                background: Rectangle {
                    radius: 6
                    color: Qt.rgba(255/255, 82/255, 82/255, 0.15)
                    border.color: "#FF5252"
                    border.width: 1
                }

                onClicked: room.triggerTestError("Manual verification: Zoom SDK connection timeout (code 408)")
            }

            // Speaker test tone button
            Button {
                id: testToneBtn
                implicitHeight: 28
                text: "🔊 Audio Check"
                font.pixelSize: 11

                contentItem: Text {
                    text: testToneBtn.text
                    font: testToneBtn.font
                    color: BrandTheme.textPrimary
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }

                background: Rectangle {
                    radius: 6
                    color: BrandTheme.darkSlate
                    border.color: BrandTheme.borderSlate
                }

                onClicked: room.testSpeakerTone()
            }

            // Dismiss Error Badge button
            Button {
                id: dismissBtn
                implicitHeight: 28
                visible: room.hasBackendError
                text: "✓ Acknowledge Errors"
                font.pixelSize: 11

                contentItem: Text {
                    text: dismissBtn.text
                    font: dismissBtn.font
                    color: "#A7F3D0"
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }

                background: Rectangle {
                    radius: 6
                    color: Qt.rgba(16/255, 185/255, 129/255, 0.2)
                    border.color: "#10B981"
                }

                onClicked: room.dismissError()
            }

            Item { Layout.fillWidth: true }

            Text {
                text: "Host IP: " + room.ipAddress + " • ZR-CSAPI: :2244"
                color: BrandTheme.textMuted
                font.pixelSize: 11
                font.family: "Consolas, monospace"
            }
        }
    }
}
