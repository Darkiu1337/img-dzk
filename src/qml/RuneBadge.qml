import QtQuick

Rectangle {
    id: root
    property string text: ""
    property bool accent: false

    implicitWidth: badgeText.implicitWidth + 10
    implicitHeight: 18
    radius: Math.min(4, theme.radius)
    color: root.accent
           ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.16)
           : theme.surfaceHover
    border.width: 1
    border.color: root.accent
                  ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.45)
                  : theme.borderSubtle

    Text {
        id: badgeText
        anchors.centerIn: parent
        text: root.text
        font.pixelSize: 10
        font.weight: Font.Medium
        font.family: "monospace"
        color: root.accent ? theme.accent : theme.textSecondary
    }
}
