import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    color: theme.surface
    clip: true

    // Right 1px hairline border
    Rectangle {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 1
        color: theme.borderSubtle
    }

    Connections {
        target: folderTree
        function onPathRevealed(row) {
            if (row >= 0)
                treeList.positionViewAtIndex(row, ListView.Center)
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.rightMargin: 1
        spacing: 0

        // Header
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 34

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 8

                Text {
                    Layout.fillWidth: true
                    text: "FOLDERS"
                    font.pixelSize: 10
                    font.weight: Font.DemiBold
                    font.letterSpacing: 1.0
                    color: theme.textMuted
                }

                RuneButton {
                    compact: true
                    ghost: !folderTree.showHidden
                    active: folderTree.showHidden
                    text: ".*"
                    implicitWidth: 24
                    implicitHeight: 22
                    tooltip: "Show hidden folders"
                    onClicked: folderTree.showHidden = !folderTree.showHidden
                }
            }

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 1
                color: theme.borderSubtle
            }
        }

        // Quick jumps
        Flow {
            Layout.fillWidth: true
            Layout.leftMargin: 8
            Layout.rightMargin: 8
            Layout.topMargin: 8
            Layout.bottomMargin: 6
            spacing: 4

            Repeater {
                model: [
                    { label: "Home", path: "" },
                    { label: "Pictures", path: "/Pictures" },
                    { label: "Downloads", path: "/Downloads" },
                    { label: "Videos", path: "/Videos" },
                    { label: "/", path: "/" }
                ]
                delegate: RuneButton {
                    required property var modelData
                    compact: true
                    ghost: true
                    text: modelData.label
                    onClicked: {
                        if (modelData.path === "/") {
                            backend.openFolderFromTree("/", false)
                        } else {
                            backend.openFolderFromTree(backend.homePath + modelData.path, false)
                        }
                    }
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: theme.borderSubtle
        }

        // Tree view
        ListView {
            id: treeList
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: folderTree
            boundsBehavior: Flickable.StopAtBounds
            topMargin: 4
            bottomMargin: 4

            ScrollBar.vertical: ScrollBar {
                policy: ScrollBar.AsNeeded
                contentItem: Rectangle {
                    implicitWidth: 4
                    radius: 2
                    color: theme.borderStrong
                }
            }

            delegate: Rectangle {
                id: rowItem
                required property int index
                required property string name
                required property string path
                required property int depth
                required property bool expanded
                required property bool hasChildren
                required property bool isActiveFolder

                width: treeList.width
                height: 26
                color: isActiveFolder
                       ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.14)
                       : (rowMouse.containsMouse ? theme.surfaceHover : "transparent")

                // Active left indicator stripe
                Rectangle {
                    visible: rowItem.isActiveFolder
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    width: 2
                    color: theme.accent
                }

                Row {
                    anchors.fill: parent
                    anchors.leftMargin: 8 + Math.min(rowItem.depth, 10) * 12
                    anchors.rightMargin: 8
                    spacing: 5

                    // Expand / collapse chevron
                    Text {
                        width: 12
                        height: parent.height
                        verticalAlignment: Text.AlignVCenter
                        horizontalAlignment: Text.AlignHCenter
                        text: rowItem.hasChildren ? (rowItem.expanded ? "▾" : "▸") : ""
                        font.pixelSize: 10
                        color: theme.textMuted

                        MouseArea {
                            anchors.fill: parent
                            enabled: rowItem.hasChildren
                            cursorShape: Qt.PointingHandCursor
                            onClicked: folderTree.toggleExpand(rowItem.index)
                        }
                    }

                    Text {
                        width: Math.max(20, parent.width - 17)
                        height: parent.height
                        verticalAlignment: Text.AlignVCenter
                        text: rowItem.name
                        font.pixelSize: 12
                        font.weight: rowItem.isActiveFolder ? Font.DemiBold : Font.Normal
                        color: rowItem.isActiveFolder ? theme.accent : theme.foreground
                        elide: Text.ElideRight
                    }
                }

                MouseArea {
                    id: rowMouse
                    anchors.fill: parent
                    anchors.leftMargin: 20 + Math.min(rowItem.depth, 10) * 12
                    hoverEnabled: true
                    acceptedButtons: Qt.LeftButton | Qt.MiddleButton
                    cursorShape: Qt.PointingHandCursor
                    onClicked: function(mouse) {
                        const newTab = (mouse.button === Qt.MiddleButton) || (mouse.modifiers & Qt.ControlModifier)
                        backend.openFolderFromTree(rowItem.path, newTab)
                    }
                    onDoubleClicked: {
                        if (rowItem.hasChildren)
                            folderTree.toggleExpand(rowItem.index)
                    }
                }
            }
        }

        // Bottom recursive toggle bar
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 40
            color: theme.canvasBackground

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                height: 1
                color: theme.borderSubtle
            }

            RuneToggle {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                label: "Include subfolders"
                checked: config.recursive
                onToggled: function(v) { config.recursive = v }
            }
        }
    }
}
