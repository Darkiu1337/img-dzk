import QtQuick

Rectangle {
    id: root
    property string text: ""
    property bool accent: false

    implicitWidth: badgeText.implicitWidth + 14
    implicitHeight: 20
    radius: Math.round(height / 2)
    color: root.accent
           ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.16)
           : theme.surfaceRecessed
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
        font.family: theme.monoFont
        color: root.accent ? theme.accent : theme.textSecondary
    }
}
