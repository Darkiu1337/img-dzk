import QtQuick
import QtQuick.Controls

// Tactile Rune-style button: cached vector icon, subtle top specular highlight,
// precomputed flicker-free opaque hover colors, and lazy tooltip instantiation.
AbstractButton {
    id: root
    property bool active: false
    property bool accent: false
    property bool ghost: false
    property bool compact: false
    property bool monospace: false
    property bool alignLeft: false
    property bool pill: false
    property string iconName: ""
    property int iconSize: compact ? 13 : 14
    property string tooltip: ""
    property int fontSize: compact ? 11 : 12
    property color customTextColor: "transparent"

    readonly property bool hasText: root.text.length > 0
    readonly property bool hasIcon: root.iconName.length > 0
    readonly property int cornerRadius: root.pill ? Math.round(height / 2) : theme.controlRadius
    readonly property color resolvedTextColor: {
        if (customTextColor.a > 0) return customTextColor
        if (accent) return theme.accentForeground
        if (active) return theme.accent
        return theme.foreground
    }
    readonly property color effectiveContentColor: root.enabled ? root.resolvedTextColor : theme.textMuted
    readonly property real contentSpacing: (hasIcon && hasText) ? (compact ? 5 : 6) : 0
    readonly property real innerWidth: (hasIcon ? iconSize : 0) + contentSpacing + (hasText ? labelItem.implicitWidth : 0)

    implicitHeight: compact ? 26 : 30
    implicitWidth: (hasIcon && !hasText)
                   ? implicitHeight
                   : Math.max(implicitHeight, innerWidth + (compact ? 16 : 22))
    padding: 0
    hoverEnabled: true
    focusPolicy: Qt.NoFocus

    scale: root.down ? 0.97 : 1.0
    Behavior on scale { NumberAnimation { duration: 70; easing.type: Easing.OutCubic } }

    background: Rectangle {
        radius: root.cornerRadius
        color: {
            if (root.accent) return root.down ? Qt.darker(theme.accent, 1.15) : (root.hovered ? Qt.lighter(theme.accent, 1.08) : theme.accent)
            if (root.active) return Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, root.hovered ? 0.22 : 0.14)
            if (root.ghost) {
                if (root.down) return theme.ghostPressed
                if (root.hovered) return theme.surfaceHover
                return Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0)
            }
            if (root.down) return theme.surfaceElevatedPressed
            if (root.hovered) return theme.surfaceElevatedHover
            return theme.surfaceElevated
        }
        border.width: root.ghost && !root.active && !root.accent ? 0 : 1
        border.color: {
            if (root.accent) return theme.accent
            if (root.active) return Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.55)
            return root.hovered ? theme.borderStrong : theme.borderSubtle
        }
        Behavior on color { ColorAnimation { duration: 100 } }
        Behavior on border.color { ColorAnimation { duration: 100 } }

        // Subtle 1px top specular highlight on solid buttons
        Rectangle {
            visible: !root.ghost && !root.active && !root.accent && !root.down
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.leftMargin: Math.max(2, parent.radius - 1)
            anchors.rightMargin: Math.max(2, parent.radius - 1)
            anchors.topMargin: 1
            height: 1
            color: theme.surfaceHighlight
        }
    }

    contentItem: Item {
        Row {
            anchors.verticalCenter: parent.verticalCenter
            anchors.left: root.alignLeft ? parent.left : undefined
            anchors.leftMargin: root.alignLeft ? 8 : 0
            anchors.horizontalCenter: root.alignLeft ? undefined : parent.horizontalCenter
            spacing: root.contentSpacing

            RuneIcon {
                visible: root.hasIcon
                anchors.verticalCenter: parent.verticalCenter
                name: root.iconName
                size: root.iconSize
                color: root.effectiveContentColor
            }

            Text {
                id: labelItem
                visible: root.hasText
                anchors.verticalCenter: parent.verticalCenter
                text: root.text
                font.pixelSize: root.fontSize
                font.weight: root.active || root.accent ? Font.DemiBold : Font.Medium
                font.family: root.monospace ? theme.monoFont : theme.uiFont
                color: root.effectiveContentColor
                elide: Text.ElideRight
            }
        }
    }

    // Instantiate ToolTip lazily only while hovered so buttons don't hold idle popups.
    Loader {
        active: root.tooltip.length > 0 && root.hovered && !root.down
        sourceComponent: ToolTip {
            id: tip
            visible: true
            delay: 650
            y: root.height + 8
            padding: 0
            text: root.tooltip
            contentItem: Text {
                text: tip.text
                font.pixelSize: 11
                font.family: theme.uiFont
                color: theme.foreground
                leftPadding: 9
                rightPadding: 9
                topPadding: 5
                bottomPadding: 5
            }
            background: Rectangle {
                color: theme.surfaceElevated
                border.width: 1
                border.color: theme.borderStrong
                radius: theme.controlRadius
            }
        }
    }

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.NoButton
        cursorShape: root.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
    }
}
