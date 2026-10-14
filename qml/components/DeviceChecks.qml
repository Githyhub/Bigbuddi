import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    implicitHeight: body.implicitHeight + 40
    radius: 18
    color: BrandTheme.cardBg
    border.color: BrandTheme.borderSlate
    onVisibleChanged: { if (!visible) deviceDiagnostics.stopMicTest() }
    ColumnLayout {
        id: body
        anchors.fill: parent
        anchors.margins: 20
        spacing: 14
        Text { text: "CAMERA & MICROPHONE TEST"; color: BrandTheme.textSecondary; font.pixelSize: 11; font.bold: true; font.letterSpacing: 1 }
        Text { Layout.fillWidth: true; text: "Use Cheese to verify the webcam. Choose the camera and resolution in its preferences. Cheese opens a separate window; close it before joining a meeting or starting the built-in preview."; color: BrandTheme.textSecondary; font.pixelSize: 12; wrapMode: Text.WordWrap }
        Flow {
            Layout.fillWidth: true
            spacing: 8
            BrandButton {
                objectName: "cheeseTestButton"
                text: deviceDiagnostics.cheeseReady ? "Open Cheese" : "Cheese not installed"
                enabled: deviceDiagnostics.cheeseReady && !room.inMeeting && !deviceDiagnostics.installing
                onClicked: {
                    nativePreview.checked = false
                    deviceDiagnostics.openCameraTest()
                }
            }
            BrandButton {
                objectName: "pavucontrolButton"
                text: deviceDiagnostics.pavucontrolReady ? "Open Volume Control" : "Volume Control not installed"
                enabled: deviceDiagnostics.pavucontrolReady && !deviceDiagnostics.installing
                onClicked: deviceDiagnostics.openAudioSettings()
            }
        }
        Text { Layout.fillWidth: true; text: "In PulseAudio Volume Control, open Input Devices, unmute the webcam microphone and set it as the fallback input. During a test call or recording, check Recording and select that microphone for the active application. Audio setup is also available from the settings gear during a meeting."; color: BrandTheme.textSecondary; font.pixelSize: 12; wrapMode: Text.WordWrap }
        Text { Layout.fillWidth: true; visible: deviceDiagnostics.toolStatus.length > 0; text: deviceDiagnostics.toolStatus; color: BrandTheme.textSecondary; font.pixelSize: 12; wrapMode: Text.WordWrap }
        CheckBox {
            id: nativePreview
            objectName: "nativePreviewToggle"
            text: "Show optional built-in camera preview"
            visible: deviceDiagnostics.cameraSupportReady
            enabled: !room.inMeeting && !deviceDiagnostics.installing
        }
        Loader {
            id: cameraLoader
            Layout.fillWidth: true
            Layout.preferredHeight: item ? item.implicitHeight : 0
            active: root.visible && nativePreview.checked && !room.inMeeting && deviceDiagnostics.cameraSupportReady
            source: "CameraPreview.qml"
        }
        Text {
            Layout.fillWidth: true
            visible: !deviceDiagnostics.cameraSupportReady || cameraLoader.status === Loader.Error
            text: cameraLoader.status === Loader.Error
                  ? "The optional built-in preview could not load. Use Cheese to test the camera."
                  : "The optional Qt camera preview is unavailable. Cheese works independently of that module."
            color: BrandTheme.textSecondary
            font.pixelSize: 13
            wrapMode: Text.WordWrap
        }
        Rectangle { Layout.fillWidth: true; height: 1; color: BrandTheme.borderSlate }
        Text { text: "Microphone"; color: BrandTheme.textPrimary; font.pixelSize: 16; font.bold: true }
        Text { Layout.fillWidth: true; text: "The built-in input meter saves no audio and stops when you leave Settings, enter a meeting, or reach 60 seconds. External applications stay open until you close them."; color: BrandTheme.textSecondary; font.pixelSize: 12; wrapMode: Text.WordWrap }
        ComboBox {
            id: microphoneSelector
            objectName: "microphoneSelector"
            Layout.fillWidth: true
            model: deviceDiagnostics.microphones
            textRole: "label"
            enabled: !deviceDiagnostics.micRunning && !room.inMeeting && !deviceDiagnostics.installing
        }
        RowLayout {
            Layout.fillWidth: true
            BrandButton {
                objectName: "micTestButton"
                text: deviceDiagnostics.micRunning ? "Stop mic test" : "Start mic test"
                enabled: !room.inMeeting && !deviceDiagnostics.installing && (deviceDiagnostics.micRunning || (deviceDiagnostics.micSupportReady && microphoneSelector.count > 0))
                onClicked: {
                    if (deviceDiagnostics.micRunning) deviceDiagnostics.stopMicTest()
                    else deviceDiagnostics.startMicTest(microphoneSelector.currentIndex)
                }
            }
            Item { Layout.fillWidth: true }
            Text { text: deviceDiagnostics.micRunning ? deviceDiagnostics.micDb.toFixed(1) + " dBFS" : "Off"; color: deviceDiagnostics.micClipping ? BrandTheme.coralPink : BrandTheme.textSecondary; font.pixelSize: 12 }
        }
        Rectangle {
            Layout.fillWidth: true
            height: 14; radius: 7; color: BrandTheme.deepNavy
            Rectangle { width: parent.width * deviceDiagnostics.micLevel / 100; height: parent.height; radius: 7; color: deviceDiagnostics.micClipping ? BrandTheme.coralPink : BrandTheme.emeraldGreen }
        }
        Text { Layout.fillWidth: true; text: deviceDiagnostics.micStatus; color: BrandTheme.textSecondary; font.pixelSize: 12; wrapMode: Text.WordWrap }
        Rectangle { Layout.fillWidth: true; height: 1; color: BrandTheme.borderSlate }
        Text { Layout.fillWidth: true; text: deviceDiagnostics.driverStatus; color: BrandTheme.textSecondary; font.pixelSize: 12; wrapMode: Text.WordWrap }
        Text { Layout.fillWidth: true; text: deviceDiagnostics.supportStatus; color: BrandTheme.textSecondary; font.pixelSize: 12; wrapMode: Text.WrapAnywhere }
        Text {
            Layout.fillWidth: true
            visible: deviceDiagnostics.missingPackages.length > 0
            text: "You can also run this command in an Ubuntu terminal. If apt-get update fails, fix the reported apt error before retrying installation."
            color: BrandTheme.textSecondary
            font.pixelSize: 12
            wrapMode: Text.WordWrap
        }
        TextArea {
            objectName: "manualInstallCommand"
            Layout.fillWidth: true
            visible: deviceDiagnostics.missingPackages.length > 0
            readOnly: true
            selectByMouse: true
            wrapMode: TextEdit.WrapAnywhere
            text: "sudo apt-get update && sudo apt-get install --no-remove --no-install-recommends -y " + deviceDiagnostics.missingPackages.join(" ")
            color: BrandTheme.textPrimary
            font.family: "Monospace"
            font.pixelSize: 12
            background: Rectangle { radius: 8; color: BrandTheme.deepNavy }
        }
        Flow {
            Layout.fillWidth: true
            spacing: 8
            BrandButton { text: deviceDiagnostics.checking ? "Checking…" : "Rescan devices"; enabled: !deviceDiagnostics.checking && !deviceDiagnostics.installing; onClicked: deviceDiagnostics.refreshSupport() }
            BrandButton {
                objectName: "reviewDeviceInstall"
                text: deviceDiagnostics.installing ? "Installing…" : "Review installation"
                visible: deviceDiagnostics.missingPackages.length > 0 || deviceDiagnostics.installing
                enabled: deviceDiagnostics.canInstall
                onClicked: deviceDiagnostics.installSuggested()
            }
        }
    }
}
