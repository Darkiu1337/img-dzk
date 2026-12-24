import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Unified Rune-style dropdown matching SettingsDialog and Acervo's AppSelect.
Item {
    id: sel
    property var model: []
    property int currentIndex: 0
    property bool compact: false
    property bool controlled: true
    signal activated(int index)

    readonly property string currentText: (model && currentIndex >= 0 && currentIndex < model.length)
                                          ? String(model[currentIndex]) : ""

    implicitWidth: Math.max(160, boxRow.implicitWidth + 24)
    implicitHeight: compact ? 28 : 34

    Rectangle {
        id: trigger
        anchors.fill: parent
        radius: theme.controlRadius
        color: ma.pressed ? theme.surfaceElevatedPressed : (ma.containsMouse ? theme.surfaceElevatedHover : theme.surfaceElevated)
        border.width: 1
        border.color: pop.opened ? theme.accent : (ma.containsMouse ? theme.borderStrong : theme.borderSubtle)

        Behavior on color { ColorAnimation { duration: 100; easing.type: Easing.OutCubic } }
        Behavior on border.color { ColorAnimation { duration: 100; easing.type: Easing.OutCubic } }

        RowLayout {
            id: boxRow
            anchors.fill: parent
            anchors.leftMargin: 10
            anchors.rightMargin: 8
            spacing: 6

            Text {
                text: sel.currentText
                color: theme.foreground
                font.family: theme.uiFont
                font.pixelSize: sel.compact ? 11 : 12
                font.weight: Font.Medium
                elide: Text.ElideRight
                Layout.fillWidth: true
                Layout.minimumWidth: 0
            }

            RuneIcon {
                name: "chevron-down"
                size: 13
                color: theme.textSecondary
            }
        }

        MouseArea {
            id: ma
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: {
                if (pop.opened) {
                    pop.close()
                } else {
                    const win = sel.Window.window
                    const globalBottom = trigger.mapToItem(null, 0, trigger.height).y
                    const popH = Math.min(280, (sel.model ? sel.model.length * 32 - 2 : 0) + 10)
                    if (win && (globalBottom + popH + 12 > win.height))
                        pop.y = -popH - 4
                    else
                        pop.y = trigger.height + 4
                    pop.open()
                }
            }
        }
    }

    Popup {
        id: pop
        y: trigger.height + 4
        width: Math.max(trigger.width, 200)
        height: Math.min(280, (sel.model ? sel.model.length * 32 - 2 : 0) + 10)
        padding: 4
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
        enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: 100; easing.type: Easing.OutCubic } }
        exit: Transition { NumberAnimation { property: "opacity"; from: 1; to: 0; duration: 80; easing.type: Easing.OutCubic } }

        onOpened: {
            if (sel.currentIndex >= 0 && sel.currentIndex < list.count) {
                list.positionViewAtIndex(sel.currentIndex, ListView.Contain)
                Qt.callLater(function() {
                    if (pop.opened && sel.currentIndex >= 0 && sel.currentIndex < list.count)
                        list.positionViewAtIndex(sel.currentIndex, ListView.Contain)
                })
            }
        }

        background: Rectangle {
            color: theme.surfaceElevated
            border.width: 1
            border.color: theme.borderStrong
            radius: theme.panelRadius
        }

        contentItem: Item {
            ListView {
                id: list
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                anchors.left: parent.left
                anchors.right: selScroll.left
                anchors.rightMargin: 2
                clip: true
                pixelAligned: true
                model: sel.model
                spacing: 2
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: selScroll

                delegate: Rectangle {
                    required property int index
                    required property var modelData
                    readonly property bool isCur: index === sel.currentIndex
                    width: list.width
                    height: 30
                    radius: theme.controlRadius
                    color: isCur
                           ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.14)
                           : (optMa.containsMouse ? theme.surfaceHover : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0))

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 10
                        anchors.rightMargin: 10
                        spacing: 6

                        Text {
                            text: String(modelData)
                            color: isCur ? theme.accent : theme.foreground
                            font.family: theme.uiFont
                            font.pixelSize: 12
                            font.weight: isCur ? Font.DemiBold : Font.Normal
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                        }
                        RuneIcon {
                            visible: isCur
                            name: "check"
                            size: 13
                            color: theme.accent
                        }
                    }

                    MouseArea {
                        id: optMa
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            if (!sel.controlled)
                                sel.currentIndex = index
                            sel.activated(index)
                            pop.close()
                        }
                    }
                }
            }

            ScrollBar {
                id: selScroll
                orientation: Qt.Vertical
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                anchors.right: parent.right
                width: 6
                policy: ScrollBar.AlwaysOn
                hoverEnabled: true
                leftPadding: 1
                rightPadding: 1
                opacity: size < 1.0 ? 1.0 : 0.0
                enabled: size < 1.0
                contentItem: Rectangle {
                    implicitWidth: 4
                    radius: 2
                    color: selScroll.pressed
                        ? theme.accent
                        : (selScroll.hovered ? theme.textMuted : theme.borderStrong)
                }
                background: Rectangle { color: "transparent" }
            }
        }
    }
}
