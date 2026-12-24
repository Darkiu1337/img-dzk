import QtQuick

// Minimal Rune-style boolean toggle switch.
Item {
    id: root
    property bool checked: false
    property string label: ""
    property string description: ""
    signal toggled(bool value)

    implicitHeight: description.length > 0 ? 40 : 28
    implicitWidth: 260

    Row {
        anchors.fill: parent
        spacing: 12

        Column {
            width: Math.max(80, parent.width - switchTrack.width - 12)
            anchors.verticalCenter: parent.verticalCenter
            spacing: 1

            Text {
                width: parent.width
                text: root.label
                font.pixelSize: 12
                color: theme.foreground
                elide: Text.ElideRight
            }
            Text {
                width: parent.width
                visible: root.description.length > 0
                text: root.description
                font.pixelSize: 11
                color: theme.textMuted
                elide: Text.ElideRight
            }
        }

        Rectangle {
            id: switchTrack
            width: 34
            height: 18
            anchors.verticalCenter: parent.verticalCenter
            radius: 9
            color: root.checked ? theme.accent : Qt.tint(theme.surface, theme.surfaceHover)
            border.width: 1
            border.color: root.checked ? theme.accent : theme.borderStrong

            Behavior on color { ColorAnimation { duration: 120 } }

            Rectangle {
                width: 12
                height: 12
                radius: 6
                y: 2
                x: root.checked ? 19 : 2
                color: root.checked ? theme.accentForeground : theme.foreground
                Behavior on x { NumberAnimation { duration: 120; easing.type: Easing.OutCubic } }
            }
        }
    }

    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onClicked: root.toggled(!root.checked)
    }
}
