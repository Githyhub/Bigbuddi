import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtMultimedia

// Lazy-loaded: the rest of the app still runs when QtMultimedia is not installed.
Item {
    id: root
    // Explicit preview footprint avoids a Qt 6.2 layout feedback loop between
    // aspect-ratio video sizing and the surrounding Loader's implicit height.
    implicitHeight: Math.min(260, width * 9 / 16) + 230
    property int framesReceived: 0
    property string cameraStatus: "Camera is off. Start a local preview to test it."
    MediaDevices { id: devices }
    CaptureSession {
        camera: Camera {
            id: camera
            objectName: "diagnosticCamera"
            cameraDevice: devices.videoInputs.length > 0
                ? devices.videoInputs[Math.max(0, Math.min(cameraSelector.currentIndex, devices.videoInputs.length - 1))]
                : devices.defaultVideoInput
            active: false
            onErrorOccurred: (error, errorString) => {
                root.cameraStatus = "Camera error: " + errorString
                console.warn("[Devices][Camera] " + errorString)
            }
            onActiveChanged: {
                root.framesReceived = 0
                root.cameraStatus = active ? "Starting local preview…" : "Camera is off."
                console.info("[Devices][Camera] Local preview " + (active ? "started" : "stopped"))
            }
        }
        videoOutput: preview
    }
    Connections {
        target: preview.videoSink
        function onVideoFrameChanged() {
            if (camera.active && root.framesReceived === 0) {
                root.framesReceived = 1
                root.cameraStatus = "Receiving camera frames locally."
            }
        }
    }
    Timer {
        interval: 5000
        running: camera.active && root.framesReceived === 0
        onTriggered: root.cameraStatus = "No camera frames received. Check permissions, USB connection, or whether another app is using the camera."
    }
    onVisibleChanged: { if (!visible) camera.stop() }
    Component.onDestruction: camera.stop()
    ColumnLayout {
        id: content
        anchors.left: parent.left
        anchors.right: parent.right
        spacing: 12
        Text { text: "Camera preview"; color: BrandTheme.textPrimary; font.pixelSize: 16; font.bold: true }
        ComboBox {
            id: cameraSelector
            Layout.fillWidth: true
            model: devices.videoInputs
            textRole: "description"
            enabled: !camera.active
        }
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(260, width * 9 / 16)
            color: BrandTheme.deepNavy
            radius: 12
            clip: true
            VideoOutput { id: preview; anchors.fill: parent; fillMode: VideoOutput.PreserveAspectFit; visible: camera.active }
            Text { anchors.centerIn: parent; text: devices.videoInputs.length ? "Camera is off" : "No camera detected"; color: BrandTheme.text; visible: !camera.active }
        }
        Button {
            text: camera.active ? "Stop camera test" : "Start camera test"
            enabled: devices.videoInputs.length > 0
            onClicked: {
                if (camera.active) { camera.stop(); return }
                // Prefer a modest native format to keep ARM preview costs low.
                var formats = camera.cameraDevice.videoFormats
                var best = -1
                var score = 1e9
                for (var i = 0; i < formats.length; i++) {
                    var s = Math.abs(formats[i].resolution.width - 640) + Math.abs(formats[i].resolution.height - 480)
                    if (formats[i].maxFrameRate < 15) s += 10000
                    if (s < score) { best = i; score = s }
                }
                if (best >= 0) camera.cameraFormat = formats[best]
                camera.start()
            }
        }
        Text { Layout.fillWidth: true; text: root.cameraStatus; color: BrandTheme.textSecondary; font.pixelSize: 12; wrapMode: Text.WordWrap }
    }
}
