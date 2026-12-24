import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1200
    height: 800
    minimumWidth: 680
    minimumHeight: 480
    visible: true
    color: theme.canvasBackground
    font.family: theme.uiFont
    title: backend.hasFile
           ? ((editor.dirty ? "● " : "") + backend.currentFileName + " — img-dzk")
           : "img-dzk"

    readonly property bool isFullscreen: win.visibility === Window.FullScreen
    readonly property bool typing: settingsDialog.opened || resizeDialog.opened
                                   || infoSidebar.searchFocused || canvas.cropMode
    readonly property bool singleKeyEnabled: !settingsDialog.opened && !resizeDialog.opened
                                             && !infoSidebar.searchFocused

    function toggleFullscreen() {
        if (win.visibility === Window.FullScreen)
            win.showNormal()
        else
            win.showFullScreen()
    }

    // Brief centered OSD pill for video seek / volume feedback
    property string osdText: ""
    property bool osdVisible: false
    Timer {
        id: osdTimer
        interval: 900
        onTriggered: win.osdVisible = false
    }
    function showOsd(text) {
        osdText = text
        osdVisible = true
        osdTimer.restart()
    }

    // Drag & drop files or folders anywhere onto the window
    DropArea {
        anchors.fill: parent
        z: 100
        onDropped: function(drop) {
            if (drop.hasUrls) {
                const list = []
                for (let i = 0; i < drop.urls.length; ++i)
                    list.push(drop.urls[i].toString())
                backend.openPaths(list)
            }
        }
    }

    // --- Configurable Shortcuts ---
    Shortcut { sequence: config.keybind("next_file"); enabled: !settingsDialog.opened; onActivated: backend.nextFile() }
    Shortcut { sequence: config.keybind("prev_file"); enabled: !settingsDialog.opened; onActivated: backend.prevFile() }
    Shortcut { sequence: config.keybind("first_file"); enabled: !settingsDialog.opened; onActivated: backend.firstFile() }
    Shortcut { sequence: config.keybind("last_file"); enabled: !settingsDialog.opened; onActivated: backend.lastFile() }

    // Bare arrow keys: seek & volume on video, pan canvas on image (also allowed while cropping)
    Shortcut {
        sequence: "Left"
        enabled: win.singleKeyEnabled && backend.hasFile
        onActivated: {
            if (canvas.isVideo && canvas.videoItem) {
                canvas.videoItem.seekRelative(-config.seekStepSeconds)
                win.showOsd("−" + config.seekStepSeconds + "s")
            } else {
                canvas.panBy(config.panStepPx, 0)
            }
        }
    }
    Shortcut {
        sequence: "Right"
        enabled: win.singleKeyEnabled && backend.hasFile
        onActivated: {
            if (canvas.isVideo && canvas.videoItem) {
                canvas.videoItem.seekRelative(config.seekStepSeconds)
                win.showOsd("+" + config.seekStepSeconds + "s")
            } else {
                canvas.panBy(-config.panStepPx, 0)
            }
        }
    }
    Shortcut {
        sequence: "Up"
        enabled: win.singleKeyEnabled && backend.hasFile
        onActivated: {
            if (canvas.isVideo && canvas.videoItem) {
                canvas.videoItem.adjustVolume(config.volumeStep)
                win.showOsd("Vol " + Math.round(canvas.videoItem.volume) + "%")
            } else {
                canvas.panBy(0, config.panStepPx)
            }
        }
    }
    Shortcut {
        sequence: "Down"
        enabled: win.singleKeyEnabled && backend.hasFile
        onActivated: {
            if (canvas.isVideo && canvas.videoItem) {
                canvas.videoItem.adjustVolume(-config.volumeStep)
                win.showOsd("Vol " + Math.round(canvas.videoItem.volume) + "%")
            } else {
                canvas.panBy(0, -config.panStepPx)
            }
        }
    }
    Shortcut { sequence: "Shift+Left"; enabled: win.singleKeyEnabled; onActivated: canvas.panBy(config.panStepPx * 3, 0) }
    Shortcut { sequence: "Shift+Right"; enabled: win.singleKeyEnabled; onActivated: canvas.panBy(-config.panStepPx * 3, 0) }
    Shortcut { sequence: "Shift+Up"; enabled: win.singleKeyEnabled; onActivated: canvas.panBy(0, config.panStepPx * 3) }
    Shortcut { sequence: "Shift+Down"; enabled: win.singleKeyEnabled; onActivated: canvas.panBy(0, -config.panStepPx * 3) }

    // Zoom & View (supports both images and videos)
    Shortcut {
        sequence: config.keybind("zoom_in")
        enabled: win.singleKeyEnabled
        onActivated: {
            canvas.zoomBy(config.zoomStepFactor)
            if (canvas.isVideo) win.showOsd(Math.round(canvas.zoom * 100) + "%")
        }
    }
    Shortcut {
        sequence: config.keybind("zoom_in_alt")
        enabled: win.singleKeyEnabled
        onActivated: {
            canvas.zoomBy(config.zoomStepFactor)
            if (canvas.isVideo) win.showOsd(Math.round(canvas.zoom * 100) + "%")
        }
    }
    Shortcut {
        sequence: config.keybind("zoom_out")
        enabled: win.singleKeyEnabled
        onActivated: {
            canvas.zoomBy(1.0 / config.zoomStepFactor)
            if (canvas.isVideo) win.showOsd(Math.round(canvas.zoom * 100) + "%")
        }
    }
    Shortcut {
        sequence: config.keybind("zoom_fit")
        enabled: win.singleKeyEnabled
        onActivated: {
            canvas.applyAutoFit()
            if (canvas.isVideo) win.showOsd("100%")
        }
    }
    Shortcut {
        sequence: config.keybind("zoom_fit_alt")
        enabled: win.singleKeyEnabled
        onActivated: {
            canvas.applyAutoFit()
            if (canvas.isVideo) win.showOsd("100%")
        }
    }
    Shortcut {
        sequence: config.keybind("zoom_original")
        enabled: win.singleKeyEnabled
        onActivated: {
            canvas.setActualSize()
            if (canvas.isVideo) win.showOsd("100%")
        }
    }
    Shortcut { sequence: config.keybind("zoom_fit_width"); enabled: win.singleKeyEnabled && !canvas.isVideo; onActivated: canvas.setFitWidth() }
    Shortcut {
        sequence: config.keybind("toggle_persist_zoom")
        enabled: win.singleKeyEnabled
        onActivated: {
            config.persistZoom = !config.persistZoom
            backend.showToast(config.persistZoom ? "Zoom lock enabled" : "Zoom lock disabled")
        }
    }

    // Editing
    Shortcut { sequence: config.keybind("rotate_cw"); enabled: win.singleKeyEnabled && backend.currentMediaKind === "image"; onActivated: backend.rotateCW() }
    Shortcut { sequence: config.keybind("rotate_ccw"); enabled: win.singleKeyEnabled && backend.currentMediaKind === "image"; onActivated: backend.rotateCCW() }
    Shortcut { sequence: config.keybind("flip_h"); enabled: win.singleKeyEnabled && backend.currentMediaKind === "image"; onActivated: backend.flipH() }
    Shortcut { sequence: config.keybind("flip_v"); enabled: win.singleKeyEnabled && backend.currentMediaKind === "image"; onActivated: backend.flipV() }
    Shortcut { sequence: config.keybind("crop"); enabled: win.singleKeyEnabled && backend.currentMediaKind === "image"; onActivated: canvas.cropMode = !canvas.cropMode }
    Shortcut { sequence: config.keybind("resize"); enabled: win.singleKeyEnabled && backend.currentMediaKind === "image"; onActivated: resizeDialog.open() }
    Shortcut { sequence: config.keybind("save"); enabled: editor.dirty; onActivated: backend.saveEdit() }
    Shortcut { sequence: config.keybind("save_as"); enabled: backend.hasFile && !canvas.isVideo; onActivated: backend.requestSaveAs() }
    Shortcut { sequence: config.keybind("undo"); enabled: editor.canUndo; onActivated: backend.undoEdit() }
    Shortcut { sequence: config.keybind("redo"); enabled: editor.canRedo; onActivated: backend.redoEdit() }
    Shortcut { sequence: config.keybind("copy_image"); enabled: backend.hasFile && !canvas.isVideo && !infoSidebar.searchFocused; onActivated: backend.copyImage() }
    Shortcut { sequence: config.keybind("copy_path"); enabled: backend.hasFile; onActivated: backend.copyFilePath() }
    Shortcut { sequence: config.keybind("trash"); enabled: win.singleKeyEnabled && backend.hasFile; onActivated: backend.trashCurrentFile() }

    // Panels & Window
    Shortcut { sequence: config.keybind("toggle_info"); enabled: win.singleKeyEnabled; onActivated: config.showInfoSidebar = !config.showInfoSidebar }
    Shortcut { sequence: config.keybind("toggle_tree"); enabled: win.singleKeyEnabled; onActivated: config.showFolderTree = !config.showFolderTree }
    Shortcut {
        sequence: config.keybind("toggle_filmstrip")
        enabled: win.singleKeyEnabled
        onActivated: {
            config.showFilmstrip = !config.showFilmstrip
            if (config.showFilmstrip) filmstrip.poke()
        }
    }
    Shortcut { sequence: config.keybind("toggle_fullscreen"); onActivated: win.toggleFullscreen() }
    Shortcut {
        sequence: "Escape"
        enabled: !settingsDialog.opened && !resizeDialog.opened && !helpOverlay.opened
                 && !canvas.cropMode && win.isFullscreen
        onActivated: win.showNormal()
    }
    Shortcut { sequence: config.keybind("open_file"); onActivated: backend.requestOpenFile() }
    Shortcut { sequence: config.keybind("open_folder"); onActivated: backend.requestOpenFolder() }
    Shortcut { sequence: config.keybind("close_tab"); onActivated: if (tabsModel.activeTabIndex >= 0) tabsModel.closeTab(tabsModel.activeTabIndex) }
    Shortcut { sequence: config.keybind("next_tab"); onActivated: tabsModel.nextTab() }
    Shortcut { sequence: config.keybind("prev_tab"); onActivated: tabsModel.prevTab() }
    Shortcut { sequence: config.keybind("settings"); onActivated: settingsDialog.opened ? settingsDialog.close() : settingsDialog.open() }
    Shortcut { sequence: config.keybind("help"); enabled: win.singleKeyEnabled; onActivated: helpOverlay.opened ? helpOverlay.close() : helpOverlay.open() }
    Shortcut { sequence: config.keybind("quit"); enabled: win.singleKeyEnabled && !canvas.cropMode; onActivated: Qt.quit() }
    Shortcut { sequence: config.keybind("quit_alt"); onActivated: Qt.quit() }

    // Video shortcuts
    Shortcut {
        sequence: config.keybind("play_pause")
        enabled: win.singleKeyEnabled
        onActivated: {
            if (canvas.isVideo && canvas.videoItem) {
                canvas.videoItem.togglePause()
                win.showOsd(canvas.videoItem.paused ? "Paused" : "Playing")
            } else if (canvas.isAnimated) {
                canvas.animatedPaused = !canvas.animatedPaused
                win.showOsd(canvas.animatedPaused ? "Paused" : "Playing")
            }
        }
    }
    Shortcut {
        sequence: config.keybind("mute")
        enabled: win.singleKeyEnabled && canvas.isVideo
        onActivated: {
            if (canvas.videoItem) {
                canvas.videoItem.toggleMute()
                win.showOsd(canvas.videoItem.muted ? "Muted" : "Unmuted")
            }
        }
    }
    Shortcut {
        sequence: config.keybind("toggle_loop")
        enabled: win.singleKeyEnabled && canvas.isVideo
        onActivated: {
            if (canvas.videoItem) {
                canvas.videoItem.setLoop(!canvas.videoItem.loop)
                config.loopVideo = canvas.videoItem.loop
                win.showOsd(canvas.videoItem.loop ? "Loop: On" : "Loop: Off")
            }
        }
    }
    Shortcut { sequence: config.keybind("frame_prev"); enabled: win.singleKeyEnabled && canvas.isVideo; onActivated: if (canvas.videoItem) canvas.videoItem.stepFrameBackward() }
    Shortcut { sequence: config.keybind("frame_next"); enabled: win.singleKeyEnabled && canvas.isVideo; onActivated: if (canvas.videoItem) canvas.videoItem.stepFrameForward() }
    Shortcut {
        sequence: config.keybind("speed_down")
        enabled: win.singleKeyEnabled && canvas.isVideo
        onActivated: {
            if (canvas.videoItem) {
                canvas.videoItem.setSpeed(canvas.videoItem.speed - 0.25)
                win.showOsd(canvas.videoItem.speed.toFixed(2).replace(/\.00$/, "") + "x")
            }
        }
    }
    Shortcut {
        sequence: config.keybind("speed_up")
        enabled: win.singleKeyEnabled && canvas.isVideo
        onActivated: {
            if (canvas.videoItem) {
                canvas.videoItem.setSpeed(canvas.videoItem.speed + 0.25)
                win.showOsd(canvas.videoItem.speed.toFixed(2).replace(/\.00$/, "") + "x")
            }
        }
    }

    // --- Main Layout ---
    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        TopBar {
            Layout.fillWidth: true
            visible: config.showTopBar && !win.isFullscreen
            currentZoom: canvas.zoom
            cropActive: canvas.cropMode
            onOpenFileClicked: backend.requestOpenFile()
            onToggleTreeClicked: config.showFolderTree = !config.showFolderTree
            onToggleInfoClicked: config.showInfoSidebar = !config.showInfoSidebar
            onToggleFilmstripClicked: {
                config.showFilmstrip = !config.showFilmstrip
                if (config.showFilmstrip) filmstrip.poke()
            }
            onToggleCropClicked: canvas.cropMode = !canvas.cropMode
            onToggleSettingsClicked: settingsDialog.open()
            onToggleHelpClicked: helpOverlay.open()
            onZoomResetFit: canvas.applyAutoFit()
            onZoomActual: canvas.setActualSize()
            onZoomFitWidth: canvas.setFitWidth()
            onResizeClicked: resizeDialog.open()
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // Left Folder Tree Sidebar + resize handle
            FolderTreeSidebar {
                id: treeSidebar
                Layout.preferredWidth: config.showFolderTree && !win.isFullscreen ? config.folderTreeWidth : 0
                Layout.fillHeight: true
                visible: config.showFolderTree && !win.isFullscreen
            }

            Rectangle {
                visible: treeSidebar.visible
                Layout.preferredWidth: 4
                Layout.fillHeight: true
                color: "transparent"
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.SizeHorCursor
                    preventStealing: true
                    property real startX: 0
                    property int startW: 0
                    onPressed: function(m) { startX = mapToGlobal(m.x, 0).x; startW = config.folderTreeWidth }
                    onPositionChanged: function(m) {
                        if (!pressed) return
                        config.folderTreeWidth = startW + (mapToGlobal(m.x, 0).x - startX)
                    }
                }
            }

            // Center Full-Bleed Canvas + Floating Overlays
            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                MediaCanvas {
                    id: canvas
                    objectName: "canvas"
                    anchors.fill: parent
                    keepCursorVisible: videoHud.interacting || filmstrip.shouldShow
                                       || settingsDialog.opened || resizeDialog.opened || helpOverlay.opened
                    onToggleFullscreenRequested: win.toggleFullscreen()
                    onVideoOsd: function(t) { win.showOsd(t) }
                    onPointerMoved: if (canvas.isVideo) videoHud.poke()
                    onCropApplied: function(x, y, w, h) { backend.cropCurrent(x, y, w, h) }
                }

                // Floating Video Playback HUD
                VideoHud {
                    id: videoHud
                    active: canvas.isVideo && backend.hasFile
                    isFullscreen: win.isFullscreen
                    player: canvas.videoItem
                    onToggleFullscreen: win.toggleFullscreen()
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: filmstrip.shouldShow ? (filmstrip.height + 14) : 18
                    width: Math.min(620, parent.width - 36)
                    z: 15
                    Behavior on anchors.bottomMargin { NumberAnimation { duration: 150; easing.type: Easing.OutCubic } }
                }

                // Floating Bottom Auto-Hiding Filmstrip
                ThumbnailStrip {
                    id: filmstrip
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    z: 14
                }

                // Center OSD pill (video seek / volume / state)
                Rectangle {
                    anchors.centerIn: parent
                    visible: win.osdVisible
                    width: osdLabel.implicitWidth + 32
                    height: 36
                    radius: 18
                    color: Qt.rgba(theme.surfaceElevated.r, theme.surfaceElevated.g, theme.surfaceElevated.b, 0.92)
                    border.width: 1
                    border.color: theme.borderStrong
                    z: 30

                    Text {
                        id: osdLabel
                        anchors.centerIn: parent
                        text: win.osdText
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                        font.family: theme.monoFont
                        color: theme.foreground
                    }
                }

                // Bottom-center transient toast
                Rectangle {
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: filmstrip.shouldShow ? (filmstrip.height + 16) : 22
                    visible: backend.toastVisible
                    width: toastLabel.implicitWidth + 28
                    height: 32
                    radius: 16
                    color: theme.surfaceElevated
                    border.width: 1
                    border.color: theme.borderStrong
                    z: 31

                    Text {
                        id: toastLabel
                        anchors.centerIn: parent
                        text: backend.toastMessage
                        font.pixelSize: 12
                        font.family: theme.uiFont
                        font.weight: Font.Medium
                        color: theme.foreground
                    }
                }
            }

            // Right Info Sidebar resize handle + panel
            Rectangle {
                visible: infoSidebar.visible
                Layout.preferredWidth: 4
                Layout.fillHeight: true
                color: "transparent"
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.SizeHorCursor
                    preventStealing: true
                    property real startX: 0
                    property int startW: 0
                    onPressed: function(m) { startX = mapToGlobal(m.x, 0).x; startW = config.infoSidebarWidth }
                    onPositionChanged: function(m) {
                        if (!pressed) return
                        config.infoSidebarWidth = startW - (mapToGlobal(m.x, 0).x - startX)
                    }
                }
            }

            InfoSidebar {
                id: infoSidebar
                Layout.preferredWidth: config.showInfoSidebar && !win.isFullscreen ? config.infoSidebarWidth : 0
                Layout.fillHeight: true
                visible: config.showInfoSidebar && !win.isFullscreen
            }
        }
    }

    SettingsDialog { id: settingsDialog }
    ResizeDialog {
        id: resizeDialog
        onApplyResize: function(w, h) { backend.resizeCurrent(w, h) }
    }
    ShortcutOverlay { id: helpOverlay }
}
