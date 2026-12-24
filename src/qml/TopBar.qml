import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    property double currentZoom: 1.0
    property bool cropActive: false
    signal openFileClicked()
    signal toggleTreeClicked()
    signal toggleInfoClicked()
    signal toggleFilmstripClicked()
    signal toggleCropClicked()
    signal toggleSettingsClicked()
    signal toggleHelpClicked()
    signal zoomResetFit()
    signal zoomActual()
    signal zoomFitWidth()
    signal cycleAutoScale()
    signal resizeClicked()

    readonly property bool showTabs: tabsModel.count > 1 || (tabsModel.count === 1 && config.showTabBarWhenSingle)
    implicitHeight: (showTabs ? 32 : 0) + 44
    color: theme.surface
    z: 20

    // Bottom 1px hairline border.
    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 1
        color: theme.borderSubtle
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Smart folder tab bar (only shown when > 1 folder tab is open, or configured).
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 32
            visible: root.showTabs
            color: theme.canvasBackground

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 1
                color: theme.borderSubtle
            }

            ListView {
                anchors.fill: parent
                orientation: ListView.Horizontal
                clip: true
                model: tabsModel
                boundsBehavior: Flickable.StopAtBounds

                delegate: Rectangle {
                    id: tabItem
                    required property int index
                    required property string folderName
                    required property string folderPath
                    required property int fileCount
                    required property bool isActive

                    height: 32
                    width: Math.min(240, Math.max(120, tabRow.implicitWidth + 46))
                    color: isActive ? theme.surface : (tabMouse.containsMouse ? theme.surfaceHover : "transparent")

                    // Right divider
                    Rectangle {
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        width: 1
                        color: theme.borderSubtle
                    }

                    // Rounded active bottom accent indicator
                    Rectangle {
                        visible: tabItem.isActive
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.leftMargin: 8
                        anchors.rightMargin: 8
                        anchors.bottom: parent.bottom
                        height: 2
                        radius: 1
                        color: theme.accent
                    }

                    MouseArea {
                        id: tabMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        acceptedButtons: Qt.LeftButton | Qt.MiddleButton
                        cursorShape: Qt.PointingHandCursor
                        onClicked: function(mouse) {
                            if (mouse.button === Qt.MiddleButton) {
                                tabsModel.closeTab(tabItem.index)
                            } else {
                                tabsModel.setActiveTabIndex(tabItem.index)
                            }
                        }
                    }

                    RowLayout {
                        id: tabRow
                        anchors.left: parent.left
                        anchors.leftMargin: 10
                        anchors.right: closeBtn.left
                        anchors.rightMargin: 6
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 6

                        Text {
                            Layout.fillWidth: true
                            Layout.alignment: Qt.AlignVCenter
                            text: tabItem.folderName
                            font.pixelSize: 11
                            font.family: theme.uiFont
                            font.weight: tabItem.isActive ? Font.DemiBold : Font.Medium
                            color: tabItem.isActive ? theme.foreground : theme.textSecondary
                            elide: Text.ElideRight
                        }
                        Rectangle {
                            Layout.alignment: Qt.AlignVCenter
                            implicitWidth: countTxt.implicitWidth + 10
                            implicitHeight: 16
                            radius: 8
                            color: theme.surfaceRecessed

                            Text {
                                id: countTxt
                                anchors.centerIn: parent
                                text: tabItem.fileCount
                                font.pixelSize: 10
                                font.family: theme.monoFont
                                color: theme.textMuted
                            }
                        }
                    }

                    // Close tab button
                    Rectangle {
                        id: closeBtn
                        anchors.right: parent.right
                        anchors.rightMargin: 6
                        anchors.verticalCenter: parent.verticalCenter
                        width: 18
                        height: 18
                        radius: theme.controlRadius
                        visible: tabMouse.containsMouse || tabItem.isActive
                        color: closeMouse.containsMouse ? theme.surfaceHover : "transparent"

                        RuneIcon {
                            anchors.centerIn: parent
                            name: "x"
                            size: 11
                            color: closeMouse.containsMouse ? theme.foreground : theme.textMuted
                        }
                        MouseArea {
                            id: closeMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: tabsModel.closeTab(tabItem.index)
                        }
                    }
                }
            }
        }

        // Main compact toolbar row (44px).
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 44

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 10
                anchors.rightMargin: 10
                spacing: 7

                // Left controls: Tree, Open, File info & index
                RuneButton {
                    iconName: "sidebar-left"
                    iconSize: 15
                    ghost: !config.showFolderTree
                    active: config.showFolderTree
                    tooltip: "Folder tree (" + config.keybind("toggle_tree") + ")"
                    implicitWidth: 30
                    implicitHeight: 30
                    onClicked: root.toggleTreeClicked()
                }

                RuneButton {
                    iconName: "folder-open"
                    text: "Open"
                    compact: true
                    ghost: true
                    tooltip: "Open file (" + config.keybind("open_file") + ")"
                    onClicked: root.openFileClicked()
                }

                Rectangle {
                    Layout.preferredWidth: 1
                    Layout.preferredHeight: 18
                    color: theme.borderSubtle
                }

                // Active file title + counter pill
                RowLayout {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 80
                    spacing: 8

                    Text {
                        Layout.fillWidth: true
                        text: backend.hasFile
                              ? (editor.dirty ? "● " : "") + backend.currentFileName
                              : "img-dzk"
                        font.pixelSize: 13
                        font.family: theme.uiFont
                        font.weight: Font.DemiBold
                        color: backend.hasFile ? theme.foreground : theme.textMuted
                        elide: Text.ElideMiddle
                    }

                    RuneBadge {
                        visible: backend.hasFile && backend.totalCount > 0 && !backend.scanning
                        text: (backend.currentIndex + 1) + " / " + backend.totalCount
                    }

                    RuneButton {
                        visible: backend.scanning
                        compact: true
                        active: true
                        pill: true
                        monospace: true
                        iconName: "x"
                        iconSize: 11
                        text: "Scanning… " + backend.scannedCount
                        tooltip: "Cancel recursive folder scan"
                        onClicked: backend.cancelScan()
                    }

                    // Sort chip
                    RuneButton {
                        id: sortBtn
                        objectName: "sortBtn"
                        visible: backend.hasFile
                        compact: true
                        ghost: !sortPopup.opened
                        active: sortPopup.opened
                        iconName: config.sortAscending ? "arrow-up" : "arrow-down"
                        iconSize: 12
                        text: {
                            const names = { name: "Name", modified: "Date", created: "Created", size: "Size", type: "Type" }
                            return names[config.sortMode] || "Name"
                        }
                        tooltip: "Sort order"
                        onClicked: sortPopup.opened ? sortPopup.close() : sortPopup.open()

                        Popup {
                            id: sortPopup
                            objectName: "sortPopup"
                            parent: sortBtn
                            x: 0
                            y: sortBtn.height + 6
                            padding: 6
                            closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
                            background: Rectangle {
                                color: theme.surfaceElevated
                                border.width: 1
                                border.color: theme.borderStrong
                                radius: theme.panelRadius - 2
                            }
                            contentItem: ColumnLayout {
                                implicitWidth: 184
                                spacing: 2

                                Repeater {
                                    model: [
                                        { key: "name", label: "Name (Natural)" },
                                        { key: "modified", label: "Date Modified" },
                                        { key: "created", label: "Date Created" },
                                        { key: "size", label: "File Size" },
                                        { key: "type", label: "File Type" }
                                    ]
                                    delegate: RuneButton {
                                        required property var modelData
                                        Layout.fillWidth: true
                                        compact: true
                                        alignLeft: true
                                        ghost: config.sortMode !== modelData.key
                                        active: config.sortMode === modelData.key
                                        iconName: config.sortMode === modelData.key ? "check" : ""
                                        iconSize: 12
                                        text: modelData.label
                                        onClicked: {
                                            if (config.sortMode === modelData.key)
                                                config.sortAscending = !config.sortAscending
                                            else
                                                config.sortMode = modelData.key
                                            sortPopup.close()
                                        }
                                    }
                                }

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 1
                                    Layout.topMargin: 4
                                    Layout.bottomMargin: 4
                                    color: theme.borderSubtle
                                }

                                RuneButton {
                                    Layout.fillWidth: true
                                    compact: true
                                    alignLeft: true
                                    ghost: true
                                    iconName: config.sortAscending ? "arrow-up" : "arrow-down"
                                    iconSize: 12
                                    text: config.sortAscending ? "Order: Ascending" : "Order: Descending"
                                    onClicked: {
                                        config.sortAscending = !config.sortAscending
                                        sortPopup.close()
                                    }
                                }
                            }
                        }
                    }
                }

                // Edit actions wrapped in a recessed pill strip (images only)
                Rectangle {
                    visible: backend.hasFile && backend.currentMediaKind !== "video" && (editor.dirty || backend.currentMediaKind === "image")
                    implicitWidth: editRow.implicitWidth + 6
                    implicitHeight: 32
                    radius: theme.controlRadius + 2
                    color: theme.surfaceRecessed
                    border.width: 1
                    border.color: theme.borderSubtle

                    RowLayout {
                        id: editRow
                        anchors.centerIn: parent
                        spacing: 3

                        RuneButton {
                            visible: editor.dirty
                            compact: true
                            accent: true
                            iconName: "save"
                            iconSize: 12
                            text: "Save"
                            tooltip: "Save changes (" + config.keybind("save") + ")"
                            onClicked: backend.saveEdit()
                        }
                        RuneButton {
                            visible: editor.dirty
                            compact: true
                            ghost: true
                            iconName: "undo"
                            iconSize: 12
                            text: "Undo"
                            enabled: editor.canUndo
                            tooltip: "Undo (" + config.keybind("undo") + ")"
                            onClicked: backend.undoEdit()
                        }
                        RuneButton {
                            visible: editor.dirty
                            compact: true
                            ghost: true
                            iconName: "x"
                            iconSize: 12
                            text: "Discard"
                            tooltip: "Discard unsaved edits"
                            onClicked: backend.discardEdit()
                        }
                        RuneButton {
                            visible: backend.currentMediaKind === "image"
                            iconName: "crop"
                            iconSize: 13
                            text: "Crop"
                            compact: true
                            ghost: !root.cropActive
                            active: root.cropActive
                            tooltip: "Crop image (" + config.keybind("crop") + ")"
                            onClicked: root.toggleCropClicked()
                        }
                        RuneButton {
                            visible: backend.currentMediaKind === "image"
                            iconName: "rotate-cw"
                            iconSize: 13
                            compact: true
                            ghost: true
                            implicitWidth: 26
                            tooltip: "Rotate 90° CW (" + config.keybind("rotate_cw") + ")"
                            onClicked: backend.rotateCW()
                        }
                        RuneButton {
                            visible: backend.currentMediaKind === "image"
                            iconName: "flip-h"
                            iconSize: 13
                            compact: true
                            ghost: true
                            implicitWidth: 26
                            tooltip: "Flip horizontal (" + config.keybind("flip_h") + ")"
                            onClicked: backend.flipH()
                        }
                    }
                }

                // Zoom cluster wrapped in a recessed pill strip
                Rectangle {
                    visible: backend.hasFile
                    implicitWidth: zoomRow.implicitWidth + 6
                    implicitHeight: 32
                    radius: theme.controlRadius + 2
                    color: theme.surfaceRecessed
                    border.width: 1
                    border.color: theme.borderSubtle

                    RowLayout {
                        id: zoomRow
                        anchors.centerIn: parent
                        spacing: 3

                        // Zoom % readout + Auto-scale popup
                        RuneButton {
                            id: zoomBtn
                            objectName: "zoomBtn"
                            compact: true
                            ghost: !zoomPopup.opened
                            active: zoomPopup.opened
                            monospace: true
                            text: Math.round(root.currentZoom * 100) + "%"
                            tooltip: "Zoom & auto-scale mode"
                            onClicked: zoomPopup.opened ? zoomPopup.close() : zoomPopup.open()

                            Popup {
                                id: zoomPopup
                                objectName: "zoomPopup"
                                parent: zoomBtn
                                x: zoomBtn.width - width
                                y: zoomBtn.height + 6
                                padding: 6
                                closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
                                background: Rectangle {
                                    color: theme.surfaceElevated
                                    border.width: 1
                                    border.color: theme.borderStrong
                                    radius: theme.panelRadius - 2
                                }
                                contentItem: ColumnLayout {
                                    implicitWidth: 196
                                    spacing: 2

                                    Repeater {
                                        model: [
                                            { key: "fit", label: "Fit to window" },
                                            { key: "fit_width", label: "Fit to width (comics)" },
                                            { key: "fit_height", label: "Fit to height" },
                                            { key: "fill", label: "Fill window" },
                                            { key: "original", label: "Original size (100%)" },
                                            { key: "shrink_only", label: "Shrink only" }
                                        ]
                                        delegate: RuneButton {
                                            required property var modelData
                                            Layout.fillWidth: true
                                            compact: true
                                            alignLeft: true
                                            ghost: config.autoScaleMode !== modelData.key
                                            active: config.autoScaleMode === modelData.key
                                            iconName: config.autoScaleMode === modelData.key ? "check" : ""
                                            iconSize: 12
                                            text: modelData.label
                                            onClicked: {
                                                config.autoScaleMode = modelData.key
                                                root.zoomResetFit()
                                                zoomPopup.close()
                                            }
                                        }
                                    }

                                    Rectangle {
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 1
                                        Layout.topMargin: 4
                                        Layout.bottomMargin: 4
                                        color: theme.borderSubtle
                                    }

                                    RuneButton {
                                        Layout.fillWidth: true
                                        compact: true
                                        alignLeft: true
                                        ghost: true
                                        text: "Reset to 100%  (1)"
                                        onClicked: {
                                            root.zoomActual()
                                            zoomPopup.close()
                                        }
                                    }
                                }
                            }
                        }

                        // Zoom Persistence toggle (Lock)
                        RuneButton {
                            compact: true
                            ghost: !config.persistZoom
                            active: config.persistZoom
                            iconName: config.persistZoom ? "lock" : "unlock"
                            iconSize: 12
                            text: config.persistZoom ? "Lock" : "Auto"
                            tooltip: "Persist zoom & pan across files (" + config.keybind("toggle_persist_zoom") + ")"
                            onClicked: config.persistZoom = !config.persistZoom
                        }
                    }
                }

                // Right panel toggles: Filmstrip, Info, Settings
                RuneButton {
                    iconName: "filmstrip"
                    iconSize: 15
                    ghost: !config.showFilmstrip
                    active: config.showFilmstrip
                    implicitWidth: 30
                    implicitHeight: 30
                    tooltip: "Toggle filmstrip (" + config.keybind("toggle_filmstrip") + ")"
                    onClicked: root.toggleFilmstripClicked()
                }
                RuneButton {
                    iconName: "sidebar-right"
                    iconSize: 15
                    ghost: !config.showInfoSidebar
                    active: config.showInfoSidebar
                    implicitWidth: 30
                    implicitHeight: 30
                    tooltip: "Info sidebar (" + config.keybind("toggle_info") + ")"
                    onClicked: root.toggleInfoClicked()
                }
                RuneButton {
                    iconName: "settings"
                    iconSize: 15
                    ghost: true
                    implicitWidth: 30
                    implicitHeight: 30
                    tooltip: "Settings (" + config.keybind("settings") + ")"
                    onClicked: root.toggleSettingsClicked()
                }
            }
        }
    }
}
