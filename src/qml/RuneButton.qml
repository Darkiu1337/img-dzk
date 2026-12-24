import QtQuick
import QtQuick.Controls

// Crisp Rune-style button: hairline border, zero ripple bloat, Hyprland-matched radius.
AbstractButton {
    id: root
    property bool active: false
    property bool accent: false
    property bool ghost: false
    property bool compact: false
    property bool monospace: false
    property string tooltip: ""
    property int fontSize: compact ? 11 : 12
    property color customTextColor: "transparent"

    readonly property int cornerRadius: Math.min(6, theme.radius)
    readonly property color resolvedTextColor: {
        if (customTextColor.a > 0) return customTextColor
        if (accent) return theme.accentForeground
        if (active) return theme.accent
        return theme.foreground
    }

    implicitHeight: compact ? 24 : 28
    implicitWidth: Math.max(implicitHeight, labelItem.implicitWidth + (compact ? 14 : 18))
    hoverEnabled: true
    focusPolicy: Qt.NoFocus

    background: Rectangle {
        radius: root.cornerRadius
        color: {
            if (root.accent) return root.down ? Qt.darker(theme.accent, 1.15) : (root.hovered ? Qt.lighter(theme.accent, 1.08) : theme.accent)
            if (root.active) return Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, root.hovered ? 0.22 : 0.14)
            const pressOverlay = Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, theme.light ? 0.12 : 0.15)
            if (root.ghost) {
                if (root.down) return pressOverlay
                if (root.hovered) return theme.surfaceHover
                return Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0)
            }
            if (root.down) return Qt.tint(theme.surfaceElevated, pressOverlay)
            if (root.hovered) return Qt.tint(theme.surfaceElevated, theme.surfaceHover)
            return theme.surfaceElevated
        }
        border.width: root.ghost && !root.active && !root.accent ? 0 : 1
        border.color: {
            if (root.accent) return theme.accent
            if (root.active) return Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.55)
            return root.hovered ? theme.borderStrong : theme.borderSubtle
        }
        Behavior on color { ColorAnimation { duration: 100 } }
    }

    contentItem: Text {
        id: labelItem
        text: root.text
        font.pixelSize: root.fontSize
        font.weight: root.active || root.accent ? Font.DemiBold : Font.Normal
        font.family: root.monospace ? "monospace" : ""
        color: root.enabled ? root.resolvedTextColor : theme.textMuted
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    ToolTip {
        id: tip
        visible: root.hovered && !root.down && root.tooltip.length > 0
        delay: 700
        y: root.height + 6
        text: root.tooltip
        contentItem: Text {
            text: tip.text
            font.pixelSize: 11
            color: theme.foreground
        }
        background: Rectangle {
            color: theme.surfaceElevated
            border.width: 1
            border.color: theme.borderStrong
            radius: Math.min(4, theme.radius)
        }
    }

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.NoButton
        cursorShape: root.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
    }
}
