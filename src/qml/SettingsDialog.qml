import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: root
    anchors.centerIn: Overlay.overlay
    modal: true
    width: Math.min(740, Overlay.overlay ? Overlay.overlay.width - 60 : 740)
    height: Math.min(560, Overlay.overlay ? Overlay.overlay.height - 60 : 560)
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

    Overlay.modal: Rectangle {
        color: Qt.rgba(0, 0, 0, theme.light ? 0.28 : 0.52)
    }

    background: Rectangle {
        color: theme.surface
        border.width: 1
        border.color: theme.borderStrong
        radius: theme.panelRadius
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
            Layout.preferredWidth: 184
            Layout.fillHeight: true
            color: theme.canvasBackground
            topLeftRadius: theme.panelRadius
            bottomLeftRadius: theme.panelRadius

            Rectangle {
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: 1
                color: theme.borderSubtle
            }

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 4

                Text {
                    text: "SETTINGS"
                    font.pixelSize: 10
                    font.family: theme.uiFont
                    font.weight: Font.DemiBold
                    font.letterSpacing: 1.2
                    color: theme.textMuted
                    Layout.leftMargin: 8
                    Layout.bottomMargin: 8
                }

                Repeater {
                    model: [
                        { label: "Viewer", icon: "eye" },
                        { label: "Video", icon: "film" },
                        { label: "Interface", icon: "sliders" },
                        { label: "Performance", icon: "hard-drive" },
                        { label: "Keybinds", icon: "keyboard" }
                    ]
                    delegate: RuneButton {
                        required property int index
                        required property var modelData
                        Layout.fillWidth: true
                        alignLeft: true
                        ghost: root.section !== index
                        active: root.section === index
                        iconName: modelData.icon
                        iconSize: 14
                        text: modelData.label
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
                    alignLeft: true
                    iconName: "folder-open"
                    iconSize: 12
                    text: "Open config.toml"
                    onClicked: config.openConfigFile()
                }
                RuneButton {
                    Layout.fillWidth: true
                    compact: true
                    alignLeft: true
                    ghost: true
                    iconName: "refresh"
                    iconSize: 12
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
                Layout.preferredHeight: 48

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 20
                    anchors.rightMargin: 14

                    Text {
                        Layout.fillWidth: true
                        text: ["Viewer & Zoom", "Video Player", "Interface", "Performance & Cache", "Keybindings"][root.section]
                        font.pixelSize: 15
                        font.family: theme.uiFont
                        font.weight: Font.DemiBold
                        color: theme.foreground
                    }
                    RuneButton {
                        compact: true
                        ghost: true
                        implicitWidth: 28
                        implicitHeight: 28
                        iconName: "x"
                        iconSize: 14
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
                        contentHeight: vCol.implicitHeight + 36
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds

                        ColumnLayout {
                            id: vCol
                            x: 20; y: 18
                            width: parent.width - 40
                            spacing: 12

                            // Scale mode card
                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: scaleCard.implicitHeight + 24
                                radius: theme.panelRadius - 2
                                color: theme.surfaceElevated
                                border.width: 1
                                border.color: theme.borderSubtle

                                ColumnLayout {
                                    id: scaleCard
                                    anchors.fill: parent
                                    anchors.margins: 12
                                    spacing: 10

                                    Text {
                                        text: "DEFAULT AUTO-SCALE MODE"
                                        font.pixelSize: 10
                                        font.family: theme.uiFont
                                        font.weight: Font.DemiBold
                                        font.letterSpacing: 1.0
                                        color: theme.textMuted
                                    }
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
                                                pill: true
                                                active: config.autoScaleMode === modelData.key
                                                ghost: config.autoScaleMode !== modelData.key
                                                text: modelData.label
                                                onClicked: config.autoScaleMode = modelData.key
                                            }
                                        }
                                    }
                                }
                            }

                            // Toggles card
                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: vToggleCol.implicitHeight + 16
                                radius: theme.panelRadius - 2
                                color: theme.surfaceElevated
                                border.width: 1
                                border.color: theme.borderSubtle

                                ColumnLayout {
                                    id: vToggleCol
                                    anchors.fill: parent
                                    anchors.leftMargin: 12
                                    anchors.rightMargin: 12
                                    anchors.topMargin: 8
                                    anchors.bottomMargin: 8
                                    spacing: 6

                                    RuneToggle {
                                        Layout.fillWidth: true
                                        label: "Persist zoom across images"
                                        description: "Keep zoom level when switching files (comics & comparisons)"
                                        checked: config.persistZoom
                                        onToggled: function(v) { config.persistZoom = v }
                                    }
                                    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.05) }
                                    RuneToggle {
                                        Layout.fillWidth: true
                                        label: "Persist pan position across images"
                                        description: "Keep exact viewport offset when zoom persistence is enabled"
                                        checked: config.persistPan
                                        onToggled: function(v) { config.persistPan = v }
                                    }
                                    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.05) }
                                    RuneToggle {
                                        Layout.fillWidth: true
                                        label: "Include subfolders recursively"
                                        description: "Off by default — loads only files inside the opened folder"
                                        checked: config.recursive
                                        onToggled: function(v) { config.recursive = v }
                                    }
                                    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.05) }
                                    RuneToggle {
                                        Layout.fillWidth: true
                                        label: "Checkerboard behind transparency"
                                        checked: config.checkerboard
                                        onToggled: function(v) { config.checkerboard = v }
                                    }
                                    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.05) }
                                    RuneToggle {
                                        Layout.fillWidth: true
                                        label: "ICC color management (lcms2)"
                                        description: "Convert embedded color profiles to sRGB"
                                        checked: config.colorManagement
                                        onToggled: function(v) { config.colorManagement = v }
                                    }
                                }
                            }

                            // Wheel action card
                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: wheelRow.implicitHeight + 20
                                radius: theme.panelRadius - 2
                                color: theme.surfaceElevated
                                border.width: 1
                                border.color: theme.borderSubtle

                                RowLayout {
                                    id: wheelRow
                                    anchors.fill: parent
                                    anchors.leftMargin: 12
                                    anchors.rightMargin: 12
                                    Text { Layout.fillWidth: true; text: "Mouse wheel action"; font.pixelSize: 12; font.weight: Font.Medium; font.family: theme.uiFont; color: theme.foreground }
                                    RuneButton {
                                        compact: true
                                        pill: true
                                        active: config.wheelAction === "zoom"
                                        ghost: config.wheelAction !== "zoom"
                                        text: "Zoom"
                                        onClicked: config.wheelAction = "zoom"
                                    }
                                    RuneButton {
                                        compact: true
                                        pill: true
                                        active: config.wheelAction === "navigate"
                                        ghost: config.wheelAction !== "navigate"
                                        text: "Switch file"
                                        onClicked: config.wheelAction = "navigate"
                                    }
                                }
                            }
                        }
                    }
                }

                // 1: Video
                Item {
                    Flickable {
                        anchors.fill: parent
                        contentWidth: width
                        contentHeight: vidCol.implicitHeight + 36
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds

                        ColumnLayout {
                            id: vidCol
                            x: 20; y: 18
                            width: parent.width - 40
                            spacing: 12

                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: vidCard.implicitHeight + 16
                                radius: theme.panelRadius - 2
                                color: theme.surfaceElevated
                                border.width: 1
                                border.color: theme.borderSubtle

                                ColumnLayout {
                                    id: vidCard
                                    anchors.fill: parent
                                    anchors.leftMargin: 12
                                    anchors.rightMargin: 12
                                    anchors.topMargin: 8
                                    anchors.bottomMargin: 8
                                    spacing: 8

                                    RuneToggle {
                                        Layout.fillWidth: true
                                        label: "Auto-play videos"
                                        checked: config.autoPlay
                                        onToggled: function(v) { config.autoPlay = v }
                                    }
                                    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.05) }
                                    RuneToggle {
                                        Layout.fillWidth: true
                                        label: "Loop video by default"
                                        checked: config.loopVideo
                                        onToggled: function(v) { config.loopVideo = v }
                                    }
                                }
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: vidSteps.implicitHeight + 20
                                radius: theme.panelRadius - 2
                                color: theme.surfaceElevated
                                border.width: 1
                                border.color: theme.borderSubtle

                                ColumnLayout {
                                    id: vidSteps
                                    anchors.fill: parent
                                    anchors.leftMargin: 12
                                    anchors.rightMargin: 12
                                    anchors.topMargin: 10
                                    anchors.bottomMargin: 10
                                    spacing: 10

                                    RowLayout {
                                        Layout.fillWidth: true
                                        Text { Layout.fillWidth: true; text: "Seek step (Left/Right arrows)"; font.pixelSize: 12; font.weight: Font.Medium; font.family: theme.uiFont; color: theme.foreground }
                                        RuneBadge { text: config.seekStepSeconds + " s"; accent: true }
                                        RuneButton { compact: true; iconName: "minus"; iconSize: 12; implicitWidth: 26; onClicked: config.seekStepSeconds = config.seekStepSeconds - 1 }
                                        RuneButton { compact: true; iconName: "plus"; iconSize: 12; implicitWidth: 26; onClicked: config.seekStepSeconds = config.seekStepSeconds + 1 }
                                    }
                                    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.05) }
                                    RowLayout {
                                        Layout.fillWidth: true
                                        Text { Layout.fillWidth: true; text: "Volume step (Up/Down arrows)"; font.pixelSize: 12; font.weight: Font.Medium; font.family: theme.uiFont; color: theme.foreground }
                                        RuneBadge { text: config.volumeStep + "%"; accent: true }
                                        RuneButton { compact: true; iconName: "minus"; iconSize: 12; implicitWidth: 26; onClicked: config.volumeStep = config.volumeStep - 1 }
                                        RuneButton { compact: true; iconName: "plus"; iconSize: 12; implicitWidth: 26; onClicked: config.volumeStep = config.volumeStep + 1 }
                                    }
                                    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.05) }
                                    RowLayout {
                                        Layout.fillWidth: true
                                        Text { Layout.fillWidth: true; text: "Default volume"; font.pixelSize: 12; font.weight: Font.Medium; font.family: theme.uiFont; color: theme.foreground }
                                        RuneBadge { text: config.defaultVolume + "%" }
                                        RuneButton { compact: true; iconName: "minus"; iconSize: 12; implicitWidth: 26; onClicked: config.defaultVolume = config.defaultVolume - 10 }
                                        RuneButton { compact: true; iconName: "plus"; iconSize: 12; implicitWidth: 26; onClicked: config.defaultVolume = config.defaultVolume + 10 }
                                    }
                                }
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: hwRow.implicitHeight + 20
                                radius: theme.panelRadius - 2
                                color: theme.surfaceElevated
                                border.width: 1
                                border.color: theme.borderSubtle

                                RowLayout {
                                    id: hwRow
                                    anchors.fill: parent
                                    anchors.leftMargin: 12
                                    anchors.rightMargin: 12
                                    Text { Layout.fillWidth: true; text: "Hardware decoding (mpv hwdec)"; font.pixelSize: 12; font.weight: Font.Medium; font.family: theme.uiFont; color: theme.foreground }
                                    Repeater {
                                        model: ["auto-safe", "auto", "no"]
                                        delegate: RuneButton {
                                            required property string modelData
                                            compact: true
                                            pill: true
                                            active: config.hwdec === modelData
                                            ghost: config.hwdec !== modelData
                                            text: modelData
                                            onClicked: config.hwdec = modelData
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                // 2: Interface
                Item {
                    Flickable {
                        anchors.fill: parent
                        contentWidth: width
                        contentHeight: uiCol.implicitHeight + 36
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds

                        ColumnLayout {
                            id: uiCol
                            x: 20; y: 18
                            width: parent.width - 40
                            spacing: 12

                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: fontRow.implicitHeight + 20
                                radius: theme.panelRadius - 2
                                color: theme.surfaceElevated
                                border.width: 1
                                border.color: theme.borderSubtle

                                RowLayout {
                                    id: fontRow
                                    anchors.fill: parent
                                    anchors.leftMargin: 12
                                    anchors.rightMargin: 12
                                    spacing: 12

                                    Text {
                                        Layout.fillWidth: true
                                        text: "Font"
                                        font.pixelSize: 12
                                        font.weight: Font.Medium
                                        font.family: theme.uiFont
                                        color: theme.foreground
                                    }

                                    RuneSelect {
                                        Layout.preferredWidth: 260
                                        model: ["System default (" + theme.systemFont + ")"].concat(theme.availableFonts)
                                        currentIndex: {
                                            if (!config.fontFamily || config.fontFamily.length === 0)
                                                return 0
                                            const idx = theme.availableFonts.indexOf(config.fontFamily)
                                            return idx >= 0 ? idx + 1 : 0
                                        }
                                        onActivated: function(idx) {
                                            config.fontFamily = idx === 0 ? "" : theme.availableFonts[idx - 1]
                                        }
                                    }
                                }
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: uiToggleCard.implicitHeight + 16
                                radius: theme.panelRadius - 2
                                color: theme.surfaceElevated
                                border.width: 1
                                border.color: theme.borderSubtle

                                ColumnLayout {
                                    id: uiToggleCard
                                    anchors.fill: parent
                                    anchors.leftMargin: 12
                                    anchors.rightMargin: 12
                                    anchors.topMargin: 8
                                    anchors.bottomMargin: 8
                                    spacing: 6

                                    RuneToggle {
                                        Layout.fillWidth: true
                                        label: "Show top toolbar"
                                        checked: config.showTopBar
                                        onToggled: function(v) { config.showTopBar = v }
                                    }
                                    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.05) }
                                    RuneToggle {
                                        Layout.fillWidth: true
                                        label: "Show tab bar with single folder"
                                        checked: config.showTabBarWhenSingle
                                        onToggled: function(v) { config.showTabBarWhenSingle = v }
                                    }
                                    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.05) }
                                    RuneToggle {
                                        Layout.fillWidth: true
                                        label: "Enable bottom filmstrip"
                                        description: "Toggle permanently anytime with B"
                                        checked: config.showFilmstrip
                                        onToggled: function(v) { config.showFilmstrip = v }
                                    }
                                    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.05) }
                                    RuneToggle {
                                        Layout.fillWidth: true
                                        label: "Pin filmstrip (disable auto-hide)"
                                        checked: config.filmstripPinned
                                        onToggled: function(v) { config.filmstripPinned = v }
                                    }
                                    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.05) }
                                    RuneToggle {
                                        Layout.fillWidth: true
                                        label: "Show RGB histogram in Overview"
                                        checked: config.showHistogram
                                        onToggled: function(v) { config.showHistogram = v }
                                    }
                                }
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: filmDelays.implicitHeight + 20
                                radius: theme.panelRadius - 2
                                color: theme.surfaceElevated
                                border.width: 1
                                border.color: theme.borderSubtle

                                ColumnLayout {
                                    id: filmDelays
                                    anchors.fill: parent
                                    anchors.leftMargin: 12
                                    anchors.rightMargin: 12
                                    anchors.topMargin: 10
                                    anchors.bottomMargin: 10
                                    spacing: 10

                                    RowLayout {
                                        Layout.fillWidth: true
                                        Text { Layout.fillWidth: true; text: "Filmstrip hover delay"; font.pixelSize: 12; font.weight: Font.Medium; font.family: theme.uiFont; color: theme.foreground }
                                        RuneBadge { text: config.filmstripRevealDelayMs + " ms" }
                                        RuneButton { compact: true; iconName: "minus"; iconSize: 12; implicitWidth: 26; onClicked: config.filmstripRevealDelayMs = config.filmstripRevealDelayMs - 100 }
                                        RuneButton { compact: true; iconName: "plus"; iconSize: 12; implicitWidth: 26; onClicked: config.filmstripRevealDelayMs = config.filmstripRevealDelayMs + 100 }
                                    }
                                    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.05) }
                                    RowLayout {
                                        Layout.fillWidth: true
                                        Text { Layout.fillWidth: true; text: "Filmstrip auto-hide delay"; font.pixelSize: 12; font.weight: Font.Medium; font.family: theme.uiFont; color: theme.foreground }
                                        RuneBadge { text: (config.filmstripAutoHideMs / 1000).toFixed(1) + " s" }
                                        RuneButton { compact: true; iconName: "minus"; iconSize: 12; implicitWidth: 26; onClicked: config.filmstripAutoHideMs = config.filmstripAutoHideMs - 200 }
                                        RuneButton { compact: true; iconName: "plus"; iconSize: 12; implicitWidth: 26; onClicked: config.filmstripAutoHideMs = config.filmstripAutoHideMs + 200 }
                                    }
                                }
                            }
                        }
                    }
                }

                // 3: Performance & Cache
                Item {
                    Flickable {
                        anchors.fill: parent
                        contentWidth: width
                        contentHeight: perfCol.implicitHeight + 36
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds

                        ColumnLayout {
                            id: perfCol
                            x: 20; y: 18
                            width: parent.width - 40
                            spacing: 12

                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: memCard.implicitHeight + 24
                                radius: theme.panelRadius - 2
                                color: theme.surfaceElevated
                                border.width: 1
                                border.color: theme.borderSubtle

                                ColumnLayout {
                                    id: memCard
                                    anchors.fill: parent
                                    anchors.margins: 12
                                    spacing: 10

                                    RowLayout {
                                        Layout.fillWidth: true
                                        Text { Layout.fillWidth: true; text: "Image RAM cache"; font.pixelSize: 12; font.weight: Font.Medium; font.family: theme.uiFont; color: theme.foreground }
                                        RuneBadge { text: config.imageCacheMb === 0 ? "Off" : (config.imageCacheMb + " MB"); accent: true }
                                        RuneButton { compact: true; iconName: "minus"; iconSize: 12; implicitWidth: 26; onClicked: config.imageCacheMb = Math.max(0, config.imageCacheMb - 128) }
                                        RuneButton { compact: true; iconName: "plus"; iconSize: 12; implicitWidth: 26; onClicked: config.imageCacheMb = Math.min(4096, config.imageCacheMb + 128) }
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
                                                pill: true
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

                                    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.05) }

                                    RowLayout {
                                        Layout.fillWidth: true
                                        Text { Layout.fillWidth: true; text: "Preload ahead"; font.pixelSize: 12; font.weight: Font.Medium; font.family: theme.uiFont; color: theme.foreground }
                                        RuneBadge { text: config.preloadAhead + (config.preloadAhead === 1 ? " file" : " files"); accent: true }
                                        RuneButton { compact: true; iconName: "minus"; iconSize: 12; implicitWidth: 26; onClicked: config.preloadAhead = config.preloadAhead - 1 }
                                        RuneButton { compact: true; iconName: "plus"; iconSize: 12; implicitWidth: 26; onClicked: config.preloadAhead = config.preloadAhead + 1 }
                                    }

                                    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.05) }

                                    RowLayout {
                                        Layout.fillWidth: true
                                        Text { Layout.fillWidth: true; text: "Preload behind"; font.pixelSize: 12; font.weight: Font.Medium; font.family: theme.uiFont; color: theme.foreground }
                                        RuneBadge { text: config.preloadBehind + (config.preloadBehind === 1 ? " file" : " files"); accent: true }
                                        RuneButton { compact: true; iconName: "minus"; iconSize: 12; implicitWidth: 26; onClicked: config.preloadBehind = config.preloadBehind - 1 }
                                        RuneButton { compact: true; iconName: "plus"; iconSize: 12; implicitWidth: 26; onClicked: config.preloadBehind = config.preloadBehind + 1 }
                                    }
                                }
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: thumbCardBox.implicitHeight + 20
                                radius: theme.panelRadius - 2
                                color: theme.surfaceElevated
                                border.width: 1
                                border.color: theme.borderSubtle

                                ColumnLayout {
                                    id: thumbCardBox
                                    anchors.fill: parent
                                    anchors.leftMargin: 12
                                    anchors.rightMargin: 12
                                    anchors.topMargin: 10
                                    anchors.bottomMargin: 10
                                    spacing: 10

                                    RowLayout {
                                        Layout.fillWidth: true
                                        Text { Layout.fillWidth: true; text: "Thumbnail RAM cache"; font.pixelSize: 12; font.weight: Font.Medium; font.family: theme.uiFont; color: theme.foreground }
                                        RuneBadge { text: config.thumbCacheMb + " MB" }
                                        RuneButton { compact: true; iconName: "minus"; iconSize: 12; implicitWidth: 26; onClicked: config.thumbCacheMb = Math.max(16, config.thumbCacheMb - 32) }
                                        RuneButton { compact: true; iconName: "plus"; iconSize: 12; implicitWidth: 26; onClicked: config.thumbCacheMb = Math.min(512, config.thumbCacheMb + 32) }
                                    }

                                    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.05) }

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
                                }
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: statsInner.implicitHeight + 24
                                radius: theme.panelRadius - 2
                                color: theme.surfaceRecessed
                                border.width: 1
                                border.color: theme.borderSubtle

                                ColumnLayout {
                                    id: statsInner
                                    anchors.fill: parent
                                    anchors.margins: 12
                                    spacing: 8

                                    Text {
                                        Layout.fillWidth: true
                                        text: "CACHE USAGE"
                                        font.pixelSize: 10
                                        font.family: theme.uiFont
                                        font.weight: Font.DemiBold
                                        font.letterSpacing: 1.0
                                        color: theme.textMuted
                                    }

                                    Text {
                                        Layout.fillWidth: true
                                        text: root.cacheStats
                                        font.pixelSize: 11
                                        font.family: theme.monoFont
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
                                            iconName: "refresh"
                                            iconSize: 12
                                            text: "Refresh"
                                            onClicked: root.cacheStats = backend.cacheStatsSummary()
                                        }
                                        RuneButton {
                                            compact: true
                                            iconName: "trash"
                                            iconSize: 12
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
                        anchors.margins: 14
                        spacing: 8

                        Text {
                            visible: root.recordingAction.length > 0
                            text: "Press a new key combination (Esc to cancel)…"
                            font.pixelSize: 11
                            font.family: theme.uiFont
                            color: theme.accent
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            spacing: 6

                            ListView {
                                id: kbList
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                clip: true
                                spacing: 4
                                boundsBehavior: Flickable.StopAtBounds
                                model: {
                                    // Re-evaluate whenever keybinds change
                                    const _ = config.keybinds
                                    return backend.keybindList()
                                }

                                ScrollBar.vertical: kbScrollBar

                                delegate: Rectangle {
                                    required property var modelData
                                    width: ListView.view.width
                                    height: 34
                                    radius: theme.controlRadius
                                    color: root.recordingAction === modelData.action
                                           ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.14)
                                           : theme.surfaceElevated
                                    border.width: 1
                                    border.color: root.recordingAction === modelData.action
                                                  ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.45)
                                                  : theme.borderSubtle

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 12
                                        anchors.rightMargin: 6
                                        spacing: 8

                                        Text {
                                            Layout.fillWidth: true
                                            text: modelData.label
                                            font.pixelSize: 12
                                            font.family: theme.uiFont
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

                            ScrollBar {
                                id: kbScrollBar
                                orientation: Qt.Vertical
                                Layout.fillHeight: true
                                Layout.preferredWidth: 6
                                policy: ScrollBar.AlwaysOn
                                hoverEnabled: true
                                leftPadding: 1
                                rightPadding: 1
                                opacity: size < 1.0 ? 1.0 : 0.0
                                enabled: size < 1.0
                                contentItem: Rectangle {
                                    implicitWidth: 4
                                    radius: 2
                                    color: kbScrollBar.pressed
                                        ? theme.accent
                                        : (kbScrollBar.hovered ? theme.textMuted : theme.borderStrong)
                                }
                                background: Rectangle { color: "transparent" }
                            }
                        }
                    }
                }
            }
        }
    }
}
