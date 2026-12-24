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
                    text: "FILES"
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
                    tooltip: "Show hidden files and folders"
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

        // Quick jumps — browse/expand tree without jumping the canvas to a file
        Flow {
            Layout.fillWidth: true
            Layout.leftMargin: 8
            Layout.rightMargin: 8
            Layout.topMargin: 8
            Layout.bottomMargin: 6
            spacing: 4

            Repeater {
                model: [
                    { label: "Home", path: "", isRoot: true },
                    { label: "Pictures", path: "/Pictures", isRoot: false },
                    { label: "Downloads", path: "/Downloads", isRoot: false },
                    { label: "Videos", path: "/Videos", isRoot: false },
                    { label: "/", path: "/", isRoot: true }
                ]
                delegate: RuneButton {
                    required property var modelData
                    compact: true
                    ghost: true
                    text: modelData.label
                    onClicked: {
                        if (modelData.path === "/") {
                            folderTree.browseTo("/", true)
                        } else if (modelData.path === "") {
                            folderTree.browseTo(backend.homePath, true)
                        } else {
                            folderTree.browseTo(backend.homePath + modelData.path, false)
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

        // Combined folder & media file tree
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            ListView {
                id: treeList
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: folderTree
                boundsBehavior: Flickable.StopAtBounds
                topMargin: 4
                bottomMargin: 4

                ScrollBar.vertical: treeScrollBar

            delegate: Rectangle {
                id: rowItem
                required property int index
                required property string name
                required property string path
                required property int depth
                required property bool expanded
                required property bool hasChildren
                required property bool isActiveFolder
                required property bool isDir
                required property bool isVideo
                required property bool isAnimated
                required property bool isActiveFile
                required property string sizeText
                required property string createdText

                width: treeList.width
                height: isDir ? 25 : 38
                color: {
                    if (isActiveFile)
                        return Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.16)
                    if (rowMouse.containsMouse)
                        return theme.surfaceHover
                    if (isActiveFolder)
                        return Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.05)
                    return "transparent"
                }

                // Strong left indicator stripe for active file
                Rectangle {
                    visible: rowItem.isActiveFile
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    width: 2
                    color: theme.accent
                }

                Row {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.leftMargin: 8 + Math.min(rowItem.depth, 10) * 12
                    anchors.rightMargin: rowItem.isDir ? 26 : 8
                    spacing: 5

                    // Chevron for folders, tiny media type glyph for files
                    Text {
                        width: 12
                        anchors.top: parent.top
                        height: rowItem.isDir ? 25 : 16
                        verticalAlignment: Text.AlignVCenter
                        horizontalAlignment: Text.AlignHCenter
                        text: {
                            if (rowItem.isDir)
                                return rowItem.hasChildren ? (rowItem.expanded ? "▾" : "▸") : ""
                            if (rowItem.isVideo)
                                return "▶"
                            if (rowItem.isAnimated)
                                return "◈"
                            return "▪"
                        }
                        font.pixelSize: rowItem.isDir ? 10 : 8
                        color: rowItem.isActiveFile ? theme.accent : theme.textMuted
                    }

                    Column {
                        width: Math.max(20, parent.width - 17)
                        spacing: 1

                        Text {
                            width: parent.width
                            height: rowItem.isDir ? 25 : 16
                            verticalAlignment: Text.AlignVCenter
                            text: rowItem.name
                            font.pixelSize: 12
                            font.weight: (rowItem.isActiveFile || rowItem.isActiveFolder) ? Font.DemiBold : Font.Normal
                            color: {
                                if (rowItem.isActiveFile) return theme.accent
                                if (rowItem.isDir) return theme.foreground
                                return theme.textSecondary
                            }
                            elide: Text.ElideRight
                        }

                        Text {
                            visible: !rowItem.isDir
                            width: parent.width
                            text: rowItem.createdText + " · " + rowItem.sizeText
                            font.pixelSize: 10
                            font.family: "monospace"
                            color: theme.textMuted
                            elide: Text.ElideRight
                        }
                    }
                }

                MouseArea {
                    id: rowMouse
                    anchors.fill: parent
                    anchors.rightMargin: rowItem.isDir ? 24 : 0
                    hoverEnabled: true
                    acceptedButtons: Qt.LeftButton | Qt.MiddleButton
                    cursorShape: Qt.PointingHandCursor
                    onClicked: function(mouse) {
                        if (rowItem.isDir) {
                            if (mouse.button === Qt.MiddleButton || (mouse.modifiers & Qt.ControlModifier)) {
                                backend.openFolderFromTree(rowItem.path, true)
                            } else {
                                folderTree.toggleExpand(rowItem.index)
                            }
                        } else {
                            backend.openFileFromTree(rowItem.path)
                        }
                    }
                }

                // Subtle hover action to explicitly load a whole folder into the canvas
                Rectangle {
                    visible: rowItem.isDir && (rowMouse.containsMouse || openDirMouse.containsMouse)
                    anchors.right: parent.right
                    anchors.rightMargin: 4
                    anchors.verticalCenter: parent.verticalCenter
                    width: 18
                    height: 18
                    radius: Math.min(4, theme.radius)
                    color: openDirMouse.containsMouse ? theme.surfaceElevated : "transparent"

                    Text {
                        anchors.centerIn: parent
                        text: "↗"
                        font.pixelSize: 11
                        color: openDirMouse.containsMouse ? theme.accent : theme.textMuted
                    }

                    MouseArea {
                        id: openDirMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: backend.openFolderFromTree(rowItem.path, false)
                    }

                    ToolTip {
                        visible: openDirMouse.containsMouse
                        delay: 450
                        text: "Open folder"
                        contentItem: Text {
                            text: "Open folder"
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
                    }
                }
            }

            ScrollBar {
                id: treeScrollBar
                orientation: Qt.Vertical
                readonly property bool needed: treeList.contentHeight > treeList.height
                Layout.fillHeight: true
                Layout.preferredWidth: needed ? 10 : 0
                visible: needed
                policy: ScrollBar.AlwaysOn
                hoverEnabled: true
                topPadding: 4
                bottomPadding: 4
                leftPadding: 3
                rightPadding: 3
                contentItem: Rectangle {
                    implicitWidth: 4
                    radius: 2
                    color: treeScrollBar.pressed
                        ? theme.accent
                        : (treeScrollBar.hovered ? theme.textMuted : theme.borderStrong)
                }
                background: Rectangle {
                    color: "transparent"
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
