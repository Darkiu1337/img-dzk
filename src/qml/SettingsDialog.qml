import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: root
    anchors.centerIn: Overlay.overlay
    modal: true
    width: Math.min(720, Overlay.overlay ? Overlay.overlay.width - 60 : 720)
    height: Math.min(540, Overlay.overlay ? Overlay.overlay.height - 60 : 540)
    padding: 0
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    property int section: 0
    property string recordingAction: ""
    property string cacheStats: ""

    onOpened: {
        recordingAction = ""
        cacheStats = backend.cacheStatsSummary()
        keyCatcher.forceActiveFocus()
    }
    onSectionChanged: {
        if (section === 3)
            cacheStats = backend.cacheStatsSummary()
    }

    background: Rectangle {
        color: theme.surface
        border.width: 1
        border.color: theme.borderStrong
        radius: Math.min(8, theme.radius + 2)
    }

    // Keyboard recorder when rebinding a shortcut
    Item {
        id: keyCatcher
        focus: root.recordingAction.length > 0
        Keys.onPressed: function(event) {
            if (root.recordingAction.length === 0) return
            event.accepted = true
            if (event.key === Qt.Key_Escape) {
                root.recordingAction = ""
                return
            }
            if (event.key === Qt.Key_Control || event.key === Qt.Key_Shift
                || event.key === Qt.Key_Alt || event.key === Qt.Key_Meta) {
                return
            }
            const parts = []
            if (event.modifiers & Qt.ControlModifier) parts.push("Ctrl")
            if (event.modifiers & Qt.ShiftModifier) parts.push("Shift")
            if (event.modifiers & Qt.AltModifier) parts.push("Alt")
            let name = event.text
            if (event.key === Qt.Key_Right) name = "Right"
            else if (event.key === Qt.Key_Left) name = "Left"
            else if (event.key === Qt.Key_Up) name = "Up"
            else if (event.key === Qt.Key_Down) name = "Down"
            else if (event.key === Qt.Key_Space) name = "Space"
            else if (event.key === Qt.Key_Home) name = "Home"
            else if (event.key === Qt.Key_End) name = "End"
            else if (event.key === Qt.Key_Delete) name = "Delete"
            else if (event.key === Qt.Key_Tab || event.key === Qt.Key_Backtab) name = "Tab"
            else if (event.key >= Qt.Key_F1 && event.key <= Qt.Key_F12) name = "F" + (event.key - Qt.Key_F1 + 1)
            else if (event.key >= Qt.Key_A && event.key <= Qt.Key_Z) name = String.fromCharCode(event.key)
            else if (event.key >= Qt.Key_0 && event.key <= Qt.Key_9) name = String.fromCharCode(event.key)
            else if (!name || name.trim().length === 0) return
            parts.push(name)
            config.setKeybind(root.recordingAction, parts.join("+"))
            root.recordingAction = ""
        }
    }

    contentItem: RowLayout {
        spacing: 0

        // Left category rail
        Rectangle {
            Layout.preferredWidth: 168
            Layout.fillHeight: true
            color: theme.canvasBackground

            Rectangle {
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: 1
                color: theme.borderSubtle
            }

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 10
                spacing: 4

                Text {
                    text: "SETTINGS"
                    font.pixelSize: 10
                    font.weight: Font.DemiBold
                    font.letterSpacing: 1.0
                    color: theme.textMuted
                    Layout.leftMargin: 6
                    Layout.bottomMargin: 6
                }

                Repeater {
                    model: ["Viewer", "Video", "Interface", "Performance", "Keybinds"]
                    delegate: RuneButton {
                        required property int index
                        required property string modelData
                        Layout.fillWidth: true
                        ghost: root.section !== index
                        active: root.section === index
                        text: modelData
                        onClicked: {
                            root.recordingAction = ""
                            root.section = index
                        }
                    }
                }

                Item { Layout.fillHeight: true }

                RuneButton {
                    Layout.fillWidth: true
                    compact: true
                    text: "Open config.toml"
                    onClicked: config.openConfigFile()
                }
                RuneButton {
                    Layout.fillWidth: true
                    compact: true
                    ghost: true
                    text: "Reset defaults"
                    onClicked: config.resetDefaults()
                }
            }
        }

        // Right settings page
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // Header
            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: 44

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 16
                    anchors.rightMargin: 12

                    Text {
                        Layout.fillWidth: true
                        text: ["Viewer & Zoom", "Video Player", "Interface", "Performance & Cache", "Keybindings"][root.section]
                        font.pixelSize: 14
                        font.weight: Font.DemiBold
                        color: theme.foreground
                    }
                    RuneButton {
                        compact: true
                        ghost: true
                        implicitWidth: 28
                        text: "×"
                        onClicked: root.close()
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

            StackLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                currentIndex: root.section

                // 0: Viewer
                Item {
                    Flickable {
                        anchors.fill: parent
                        contentWidth: width
                        contentHeight: vCol.implicitHeight + 32
                        clip: true

                        ColumnLayout {
                            id: vCol
                            x: 18; y: 16
                            width: parent.width - 36
                            spacing: 12

                            Text { text: "Default auto-scale mode"; font.pixelSize: 12; color: theme.textSecondary }
                            Flow {
                                Layout.fillWidth: true
                                spacing: 6
                                Repeater {
                                    model: [
                                        { key: "fit", label: "Fit" },
                                        { key: "fit_width", label: "Fit Width" },
                                        { key: "fit_height", label: "Fit Height" },
                                        { key: "fill", label: "Fill" },
                                        { key: "original", label: "100%" },
                                        { key: "shrink_only", label: "Shrink Only" }
                                    ]
                                    delegate: RuneButton {
                                        required property var modelData
                                        compact: true
                                        active: config.autoScaleMode === modelData.key
                                        ghost: config.autoScaleMode !== modelData.key
                                        text: modelData.label
                                        onClicked: config.autoScaleMode = modelData.key
                                    }
                                }
                            }

                            RuneToggle {
                                Layout.fillWidth: true
                                label: "Persist zoom across images"
                                description: "Keep zoom level when switching files (comics & comparisons)"
                                checked: config.persistZoom
                                onToggled: function(v) { config.persistZoom = v }
                            }
                            RuneToggle {
                                Layout.fillWidth: true
                                label: "Persist pan position across images"
                                description: "Keep exact viewport offset when zoom persistence is enabled"
                                checked: config.persistPan
                                onToggled: function(v) { config.persistPan = v }
                            }
                            RuneToggle {
                                Layout.fillWidth: true
                                label: "Include subfolders recursively"
                                description: "Off by default — loads only files inside the opened folder"
                                checked: config.recursive
                                onToggled: function(v) { config.recursive = v }
                            }
                            RuneToggle {
                                Layout.fillWidth: true
                                label: "Checkerboard behind transparency"
                                checked: config.checkerboard
                                onToggled: function(v) { config.checkerboard = v }
                            }
                            RuneToggle {
                                Layout.fillWidth: true
                                label: "ICC color management (lcms2)"
                                description: "Convert embedded color profiles to sRGB"
                                checked: config.colorManagement
                                onToggled: function(v) { config.colorManagement = v }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                Text { Layout.fillWidth: true; text: "Mouse wheel action"; font.pixelSize: 12; color: theme.foreground }
                                RuneButton {
                                    compact: true
                                    active: config.wheelAction === "zoom"
                                    ghost: config.wheelAction !== "zoom"
                                    text: "Zoom"
                                    onClicked: config.wheelAction = "zoom"
                                }
                                RuneButton {
                                    compact: true
                                    active: config.wheelAction === "navigate"
                                    ghost: config.wheelAction !== "navigate"
                                    text: "Switch file"
                                    onClicked: config.wheelAction = "navigate"
                                }
                            }
                        }
                    }
                }

                // 1: Video
                Item {
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 18
                        spacing: 14

                        RuneToggle {
                            Layout.fillWidth: true
                            label: "Auto-play videos"
                            checked: config.autoPlay
                            onToggled: function(v) { config.autoPlay = v }
                        }
                        RuneToggle {
                            Layout.fillWidth: true
                            label: "Loop video by default"
                            checked: config.loopVideo
                            onToggled: function(v) { config.loopVideo = v }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Text { Layout.fillWidth: true; text: "Seek step (Left/Right arrows)"; font.pixelSize: 12; color: theme.foreground }
                            RuneBadge { text: config.seekStepSeconds + " s"; accent: true }
                            RuneButton { compact: true; text: "−"; onClicked: config.seekStepSeconds = config.seekStepSeconds - 1 }
                            RuneButton { compact: true; text: "+"; onClicked: config.seekStepSeconds = config.seekStepSeconds + 1 }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Text { Layout.fillWidth: true; text: "Volume step (Up/Down arrows)"; font.pixelSize: 12; color: theme.foreground }
                            RuneBadge { text: config.volumeStep + "%"; accent: true }
                            RuneButton { compact: true; text: "−"; onClicked: config.volumeStep = config.volumeStep - 1 }
                            RuneButton { compact: true; text: "+"; onClicked: config.volumeStep = config.volumeStep + 1 }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Text { Layout.fillWidth: true; text: "Default volume"; font.pixelSize: 12; color: theme.foreground }
                            RuneBadge { text: config.defaultVolume + "%" }
                            RuneButton { compact: true; text: "−"; onClicked: config.defaultVolume = config.defaultVolume - 10 }
                            RuneButton { compact: true; text: "+"; onClicked: config.defaultVolume = config.defaultVolume + 10 }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Text { Layout.fillWidth: true; text: "Hardware decoding (mpv hwdec)"; font.pixelSize: 12; color: theme.foreground }
                            Repeater {
                                model: ["auto-safe", "auto", "no"]
                                delegate: RuneButton {
                                    required property string modelData
                                    compact: true
                                    active: config.hwdec === modelData
                                    ghost: config.hwdec !== modelData
                                    text: modelData
                                    onClicked: config.hwdec = modelData
                                }
                            }
                        }
                        Item { Layout.fillHeight: true }
                    }
                }

                // 2: Interface
                Item {
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 18
                        spacing: 14

                        RuneToggle {
                            Layout.fillWidth: true
                            label: "Show top toolbar"
                            checked: config.showTopBar
                            onToggled: function(v) { config.showTopBar = v }
                        }
                        RuneToggle {
                            Layout.fillWidth: true
                            label: "Show tab bar with single folder"
                            checked: config.showTabBarWhenSingle
                            onToggled: function(v) { config.showTabBarWhenSingle = v }
                        }
                        RuneToggle {
                            Layout.fillWidth: true
                            label: "Enable bottom filmstrip"
                            description: "Toggle permanently anytime with B"
                            checked: config.showFilmstrip
                            onToggled: function(v) { config.showFilmstrip = v }
                        }
                        RuneToggle {
                            Layout.fillWidth: true
                            label: "Pin filmstrip (disable auto-hide)"
                            checked: config.filmstripPinned
                            onToggled: function(v) { config.filmstripPinned = v }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Text { Layout.fillWidth: true; text: "Filmstrip hover delay"; font.pixelSize: 12; color: theme.foreground }
                            RuneBadge { text: config.filmstripRevealDelayMs + " ms" }
                            RuneButton { compact: true; text: "−"; onClicked: config.filmstripRevealDelayMs = config.filmstripRevealDelayMs - 100 }
                            RuneButton { compact: true; text: "+"; onClicked: config.filmstripRevealDelayMs = config.filmstripRevealDelayMs + 100 }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Text { Layout.fillWidth: true; text: "Filmstrip auto-hide delay"; font.pixelSize: 12; color: theme.foreground }
                            RuneBadge { text: (config.filmstripAutoHideMs / 1000).toFixed(1) + " s" }
                            RuneButton { compact: true; text: "−"; onClicked: config.filmstripAutoHideMs = config.filmstripAutoHideMs - 200 }
                            RuneButton { compact: true; text: "+"; onClicked: config.filmstripAutoHideMs = config.filmstripAutoHideMs + 200 }
                        }
                        RuneToggle {
                            Layout.fillWidth: true
                            label: "Show RGB histogram in Overview"
                            checked: config.showHistogram
                            onToggled: function(v) { config.showHistogram = v }
                        }
                        Item { Layout.fillHeight: true }
                    }
                }

                // 3: Performance & Cache
                Item {
                    Flickable {
                        anchors.fill: parent
                        contentWidth: width
                        contentHeight: perfCol.implicitHeight + 32
                        clip: true

                        ColumnLayout {
                            id: perfCol
                            x: 18; y: 16
                            width: parent.width - 36
                            spacing: 14

                            RowLayout {
                                Layout.fillWidth: true
                                Text { Layout.fillWidth: true; text: "Image RAM cache"; font.pixelSize: 12; color: theme.foreground }
                                RuneBadge { text: config.imageCacheMb === 0 ? "Off" : (config.imageCacheMb + " MB"); accent: true }
                                RuneButton { compact: true; text: "−"; onClicked: config.imageCacheMb = Math.max(0, config.imageCacheMb - 128) }
                                RuneButton { compact: true; text: "+"; onClicked: config.imageCacheMb = Math.min(4096, config.imageCacheMb + 128) }
                            }

                            Flow {
                                Layout.fillWidth: true
                                spacing: 6
                                Repeater {
                                    model: [
                                        { mb: 0, label: "Off" },
                                        { mb: 256, label: "256 MB" },
                                        { mb: 512, label: "512 MB" },
                                        { mb: 1024, label: "1 GB" },
                                        { mb: 2048, label: "2 GB" }
                                    ]
                                    delegate: RuneButton {
                                        required property var modelData
                                        compact: true
                                        active: config.imageCacheMb === modelData.mb
                                        ghost: config.imageCacheMb !== modelData.mb
                                        text: modelData.label
                                        onClicked: {
                                            config.imageCacheMb = modelData.mb
                                            root.cacheStats = backend.cacheStatsSummary()
                                        }
                                    }
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                Text { Layout.fillWidth: true; text: "Preload ahead"; font.pixelSize: 12; color: theme.foreground }
                                RuneBadge { text: config.preloadAhead + (config.preloadAhead === 1 ? " file" : " files"); accent: true }
                                RuneButton { compact: true; text: "−"; onClicked: config.preloadAhead = config.preloadAhead - 1 }
                                RuneButton { compact: true; text: "+"; onClicked: config.preloadAhead = config.preloadAhead + 1 }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                Text { Layout.fillWidth: true; text: "Preload behind"; font.pixelSize: 12; color: theme.foreground }
                                RuneBadge { text: config.preloadBehind + (config.preloadBehind === 1 ? " file" : " files"); accent: true }
                                RuneButton { compact: true; text: "−"; onClicked: config.preloadBehind = config.preloadBehind - 1 }
                                RuneButton { compact: true; text: "+"; onClicked: config.preloadBehind = config.preloadBehind + 1 }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                Text { Layout.fillWidth: true; text: "Thumbnail RAM cache"; font.pixelSize: 12; color: theme.foreground }
                                RuneBadge { text: config.thumbCacheMb + " MB" }
                                RuneButton { compact: true; text: "−"; onClicked: config.thumbCacheMb = Math.max(16, config.thumbCacheMb - 32) }
                                RuneButton { compact: true; text: "+"; onClicked: config.thumbCacheMb = Math.min(512, config.thumbCacheMb + 32) }
                            }

                            RuneToggle {
                                Layout.fillWidth: true
                                label: "Persistent disk thumbnail cache"
                                description: "Store generated thumbnails in ~/.cache/img-dzk/thumbs/ for instant reloads"
                                checked: config.diskThumbCache
                                onToggled: function(v) {
                                    config.diskThumbCache = v
                                    root.cacheStats = backend.cacheStatsSummary()
                                }
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: statsInner.implicitHeight + 20
                                radius: Math.min(6, theme.radius)
                                color: theme.surfaceElevated
                                border.width: 1
                                border.color: theme.borderSubtle

                                ColumnLayout {
                                    id: statsInner
                                    anchors.fill: parent
                                    anchors.margins: 10
                                    spacing: 8

                                    Text {
                                        Layout.fillWidth: true
                                        text: "CACHE USAGE"
                                        font.pixelSize: 10
                                        font.weight: Font.DemiBold
                                        font.letterSpacing: 1.0
                                        color: theme.textMuted
                                    }

                                    Text {
                                        Layout.fillWidth: true
                                        text: root.cacheStats
                                        font.pixelSize: 11
                                        font.family: "monospace"
                                        color: theme.foreground
                                        wrapMode: Text.Wrap
                                    }

                                    RowLayout {
                                        Layout.fillWidth: true
                                        spacing: 8
                                        Item { Layout.fillWidth: true }
                                        RuneButton {
                                            compact: true
                                            ghost: true
                                            text: "Refresh"
                                            onClicked: root.cacheStats = backend.cacheStatsSummary()
                                        }
                                        RuneButton {
                                            compact: true
                                            text: "Clear cache"
                                            onClicked: {
                                                backend.clearCaches()
                                                root.cacheStats = backend.cacheStatsSummary()
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                // 4: Keybinds
                Item {
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 6

                        Text {
                            visible: root.recordingAction.length > 0
                            text: "Press a new key combination (Esc to cancel)…"
                            font.pixelSize: 11
                            color: theme.accent
                        }

                        ListView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            spacing: 3
                            model: {
                                // Re-evaluate whenever keybinds change
                                const _ = config.keybinds
                                return backend.keybindList()
                            }

                            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                            delegate: Rectangle {
                                required property var modelData
                                width: ListView.view.width
                                height: 30
                                radius: Math.min(4, theme.radius)
                                color: root.recordingAction === modelData.action
                                       ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.14)
                                       : theme.surfaceElevated

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 10
                                    anchors.rightMargin: 6
                                    spacing: 8

                                    Text {
                                        Layout.fillWidth: true
                                        text: modelData.label
                                        font.pixelSize: 12
                                        color: theme.foreground
                                    }
                                    RuneButton {
                                        compact: true
                                        monospace: true
                                        active: root.recordingAction === modelData.action
                                        text: root.recordingAction === modelData.action ? "Recording…" : (modelData.sequence || "Unbound")
                                        onClicked: {
                                            root.recordingAction = modelData.action
                                            keyCatcher.forceActiveFocus()
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
