import QtQuick

// Tactile Rune-style pill toggle switch.
Item {
    id: root
    property bool checked: false
    property string label: ""
    property string description: ""
    signal toggled(bool value)

    implicitHeight: description.length > 0 ? 42 : 30
    implicitWidth: 260

    Row {
        anchors.fill: parent
        spacing: 12

        Column {
            width: Math.max(80, parent.width - switchTrack.width - 12)
            anchors.verticalCenter: parent.verticalCenter
            spacing: 2

            Text {
                width: parent.width
                text: root.label
                font.pixelSize: 12
                font.weight: Font.Medium
                font.family: theme.uiFont
                color: theme.foreground
                elide: Text.ElideRight
            }
            Text {
                width: parent.width
                visible: root.description.length > 0
                text: root.description
                font.pixelSize: 11
                font.family: theme.uiFont
                color: theme.textMuted
                elide: Text.ElideRight
            }
        }

        Rectangle {
            id: switchTrack
            width: 36
            height: 20
            anchors.verticalCenter: parent.verticalCenter
            radius: 10
            color: root.checked ? theme.accent : Qt.tint(theme.surface, theme.surfaceHover)
            border.width: 1
            border.color: {
                if (root.checked) return theme.accent
                return toggleMouse.containsMouse ? theme.foreground : theme.borderStrong
            }

            Behavior on color { ColorAnimation { duration: 120 } }
            Behavior on border.color { ColorAnimation { duration: 100 } }

            Rectangle {
                width: 14
                height: 14
                radius: 7
                y: 2
                x: root.checked ? 19 : 2
                color: root.checked ? theme.accentForeground : theme.foreground
                border.width: root.checked ? 0 : 1
                border.color: Qt.rgba(0, 0, 0, 0.18)
                Behavior on x { NumberAnimation { duration: 120; easing.type: Easing.OutCubic } }
            }
        }
    }

    MouseArea {
        id: toggleMouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: root.toggled(!root.checked)
    }
}
