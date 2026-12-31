pragma Singleton
import QtQuick

QtObject {
    readonly property FontLoader emojiFont: FontLoader { source: "qrc:/fonts/NotoColorEmoji.ttf" }
    readonly property string emojiFontFamily: emojiFont.name
    // User-supplied brand tokens. White text is used on primary/accent;
    // textMuted provides readable navy text on background/surface.
    readonly property color primary: "#00053d"
    readonly property color primaryText: "#ffffff"
    readonly property color background: "#ffffff"
    readonly property color surface: "#d1def2"
    readonly property color border: "#696b6e"
    readonly property color text: "#ffffff"
    readonly property color textMuted: "#00053d"
    readonly property color accent: "#00031f"

    // Translucent layers let the JPG show through without fading their text.
    readonly property color panelTint: Qt.rgba(primary.r, primary.g, primary.b, 0.18)
    readonly property color fieldTint: Qt.rgba(primary.r, primary.g, primary.b, 0.28)
    readonly property color buttonTint: Qt.rgba(primary.r, primary.g, primary.b, 0.35)
    readonly property color hoverTint: Qt.rgba(primary.r, primary.g, primary.b, 0.50)
    readonly property color dialogTint: Qt.rgba(accent.r, accent.g, accent.b, 0.78)
    readonly property color lineColor: Qt.rgba(text.r, text.g, text.b, 0.35)

    // Compatibility names used by the existing components.
    readonly property color midnightBlue: fieldTint
    readonly property color zoomBlue: primary
    readonly property color electricViolet: accent
    readonly property color deepNavy: fieldTint
    readonly property color cardBg: panelTint
    readonly property color darkSlate: fieldTint
    readonly property color borderSlate: lineColor
    readonly property color emeraldGreen: primary
    readonly property color coralPink: primary
    readonly property color amber: accent
    readonly property color textPrimary: text
    readonly property color textSecondary: text

    readonly property string fontFamily: "Ubuntu, -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, sans-serif"
}
