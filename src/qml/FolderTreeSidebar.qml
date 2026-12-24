import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    color: theme.surface
    clip: true

    property bool suppressRevealScroll: false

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
            if (root.suppressRevealScroll)
                return
            if (row >= 0)
                treeList.positionViewAtIndex(row, ListView.Contain)
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.rightMargin: 1
        spacing: 0

        // Header
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 38

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 8

                Text {
                    Layout.fillWidth: true
                    text: "FILES"
                    font.pixelSize: 10
                    font.family: theme.uiFont
                    font.weight: Font.DemiBold
                    font.letterSpacing: 1.2
                    color: theme.textMuted
                }

                RuneButton {
                    compact: true
                    ghost: !folderTree.showHidden
                    active: folderTree.showHidden
                    monospace: true
                    text: ".*"
                    implicitWidth: 26
                    implicitHeight: 24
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
            Layout.bottomMargin: 8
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
                    pill: true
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

        // Combined folder & media file tree with dedicated non-overlapping scrollbar gutter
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
                cacheBuffer: 1400
                pixelAligned: true
                boundsBehavior: Flickable.StopAtBounds
                topMargin: 6
                bottomMargin: 6

                ScrollBar.vertical: treeScrollBar

                delegate: Item {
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
                    required property string thumbUrl

                    width: treeList.width
                    height: isDir ? 28 : 46

                    // Inset rounded highlight pill
                    Rectangle {
                        anchors.fill: parent
                        anchors.leftMargin: 6
                        anchors.rightMargin: 6
                        anchors.topMargin: 1
                        anchors.bottomMargin: 1
                        radius: theme.controlRadius
                        color: {
                            if (rowItem.isActiveFile)
                                return Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.14)
                            if (rowMouse.containsMouse || openDirMouse.containsMouse)
                                return theme.surfaceHover
                            if (rowItem.isActiveFolder)
                                return Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.05)
                            return "transparent"
                        }
                    }

                    // Rounded left indicator pill for active file
                    Rectangle {
                        visible: rowItem.isActiveFile
                        x: 2
                        anchors.verticalCenter: parent.verticalCenter
                        width: 3
                        height: 16
                        radius: 1.5
                        color: theme.accent
                    }

                    Row {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.leftMargin: 12 + Math.min(rowItem.depth, 10) * 12
                        anchors.rightMargin: rowItem.isDir ? 32 : 12
                        spacing: 6

                        // Folder chevron + icon, or media type icon for files
                        RuneIcon {
                            visible: rowItem.isDir && rowItem.hasChildren
                            anchors.verticalCenter: parent.verticalCenter
                            name: rowItem.expanded ? "chevron-down" : "chevron-right"
                            size: 11
                            color: theme.textMuted
                        }
                        Item {
                            visible: rowItem.isDir && !rowItem.hasChildren
                            width: 11
                            height: 11
                        }

                        RuneIcon {
                            visible: rowItem.isDir
                            anchors.verticalCenter: parent.verticalCenter
                            name: "folder"
                            size: 13
                            color: rowItem.isActiveFolder ? theme.accent : theme.textSecondary
                        }

                        // Cached thumbnail preview for media files
                        Rectangle {
                            visible: !rowItem.isDir
                            anchors.verticalCenter: parent.verticalCenter
                            width: 34
                            height: 34
                            radius: Math.max(4, theme.controlRadius - 1)
                            color: theme.canvasBackground
                            border.width: 1
                            border.color: rowItem.isActiveFile ? theme.accent : theme.borderSubtle
                            clip: true

                            RuneIcon {
                                visible: sideThumb.status === Image.Error
                                anchors.centerIn: parent
                                name: {
                                    if (rowItem.isVideo) return "film"
                                    if (rowItem.isAnimated) return "sparkles"
                                    return "image"
                                }
                                size: 14
                                color: rowItem.isActiveFile ? theme.accent : theme.textMuted
                            }

                            Image {
                                id: sideThumb
                                anchors.fill: parent
                                source: rowItem.isDir ? "" : rowItem.thumbUrl
                                asynchronous: true
                                mipmap: true
                                smooth: true
                                fillMode: Image.PreserveAspectCrop
                                sourceSize.width: 220
                                sourceSize.height: 165
                            }

                            // Subtle video / GIF corner pill
                            Rectangle {
                                visible: rowItem.isVideo || rowItem.isAnimated
                                anchors.right: parent.right
                                anchors.bottom: parent.bottom
                                anchors.margins: 2
                                width: sideBadgeTxt.implicitWidth + 5
                                height: 11
                                radius: 3
                                color: "#cc000000"

                                Text {
                                    id: sideBadgeTxt
                                    anchors.centerIn: parent
                                    text: rowItem.isVideo ? "▶" : "GIF"
                                    font.pixelSize: 7
                                    font.weight: Font.Bold
                                    font.family: theme.monoFont
                                    color: "#ffffff"
                                }
                            }
                        }

                        Column {
                            width: Math.max(20, parent.width - (rowItem.isDir ? 36 : 42))
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 1

                            Text {
                                width: parent.width
                                text: rowItem.name
                                font.pixelSize: 12
                                font.family: theme.uiFont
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
                                font.family: theme.monoFont
                                color: theme.textMuted
                                elide: Text.ElideRight
                            }
                        }
                    }

                    MouseArea {
                        id: rowMouse
                        anchors.fill: parent
                        anchors.rightMargin: rowItem.isDir ? 30 : 0
                        hoverEnabled: true
                        acceptedButtons: Qt.LeftButton | Qt.MiddleButton
                        cursorShape: Qt.PointingHandCursor
                        onClicked: function(mouse) {
                            if (rowItem.isDir) {
                                if (mouse.button === Qt.MiddleButton || (mouse.modifiers & Qt.ControlModifier)) {
                                    root.suppressRevealScroll = true
                                    backend.openFolderFromTree(rowItem.path, true)
                                    root.suppressRevealScroll = false
                                } else {
                                    folderTree.toggleExpand(rowItem.index)
                                }
                            } else {
                                root.suppressRevealScroll = true
                                backend.openFileFromTree(rowItem.path)
                                root.suppressRevealScroll = false
                            }
                        }
                    }

                    // Hover action to explicitly load a whole folder into the canvas
                    Rectangle {
                        visible: rowItem.isDir && (rowMouse.containsMouse || openDirMouse.containsMouse)
                        anchors.right: parent.right
                        anchors.rightMargin: 10
                        anchors.verticalCenter: parent.verticalCenter
                        width: 20
                        height: 20
                        radius: theme.controlRadius
                        color: openDirMouse.containsMouse ? theme.surfaceElevated : "transparent"

                        RuneIcon {
                            anchors.centerIn: parent
                            name: "arrow-up-right"
                            size: 12
                            color: openDirMouse.containsMouse ? theme.accent : theme.textMuted
                        }

                        MouseArea {
                            id: openDirMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                root.suppressRevealScroll = true
                                backend.openFolderFromTree(rowItem.path, false)
                                root.suppressRevealScroll = false
                            }
                        }

                        Loader {
                            active: openDirMouse.containsMouse
                            sourceComponent: ToolTip {
                                visible: true
                                delay: 450
                                padding: 0
                                text: "Open folder"
                                contentItem: Text {
                                    text: "Open folder"
                                    font.pixelSize: 11
                                    font.family: theme.uiFont
                                    color: theme.foreground
                                    leftPadding: 8
                                    rightPadding: 8
                                    topPadding: 4
                                    bottomPadding: 4
                                }
                                background: Rectangle {
                                    color: theme.surfaceElevated
                                    border.width: 1
                                    border.color: theme.borderStrong
                                    radius: theme.controlRadius
                                }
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
            Layout.preferredHeight: 42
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
