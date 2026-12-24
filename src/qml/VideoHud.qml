import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Sleek floating glass playback bar for libmpv videos.
Rectangle {
    id: root
    property var player: null
    property bool active: false
    property bool isFullscreen: false
    property bool revealed: false
    property bool hovered: hudHover.hovered
    readonly property bool interacting: hudHover.hovered || seekBar.pressed || volSlider.pressed
    readonly property bool shouldShow: active && (revealed || interacting)
    readonly property bool compactHud: root.width < 490
    readonly property bool ultraCompactHud: root.width < 365

    signal toggleFullscreen()

    clip: true
    implicitHeight: 62
    visible: active && opacity > 0.01
    enabled: shouldShow
    opacity: shouldShow ? 1.0 : 0.0
    transform: Translate {
        y: root.shouldShow ? 0 : 12
        Behavior on y { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
    }
    Behavior on opacity { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }

    radius: theme.panelRadius + 2
    color: Qt.rgba(theme.surfaceElevated.r, theme.surfaceElevated.g, theme.surfaceElevated.b, 0.92)
    border.width: 1
    border.color: theme.borderStrong

    // Subtle 1px top specular highlight
    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.leftMargin: parent.radius
        anchors.rightMargin: parent.radius
        anchors.topMargin: 1
        height: 1
        color: theme.surfaceHighlight
    }

    function poke() {
        if (!active) return
        revealed = true
        hudHideTimer.interval = 1800
        if (!interacting)
            hudHideTimer.restart()
    }

    onActiveChanged: {
        if (active) {
            poke()
        } else {
            hudHideTimer.stop()
            revealed = false
        }
    }

    onInteractingChanged: {
        if (interacting) {
            hudHideTimer.stop()
        } else if (active && revealed) {
            hudHideTimer.interval = 700
            hudHideTimer.restart()
        }
    }

    Connections {
        target: root.player
        ignoreUnknownSignals: true
        function onSourceChanged() {
            if (root.active)
                root.poke()
        }
    }

    Timer {
        id: hudHideTimer
        interval: 1800
        repeat: false
        onTriggered: {
            if (!root.interacting)
                root.revealed = false
        }
    }

    function formatTime(sec) {
        if (!sec || sec < 0 || !isFinite(sec)) return "0:00"
        const s = Math.floor(sec)
        const h = Math.floor(s / 3600)
        const m = Math.floor((s % 3600) / 60)
        const r = s % 60
        const mm = h > 0 && m < 10 ? "0" + m : "" + m
        const rr = r < 10 ? "0" + r : "" + r
        return h > 0 ? (h + ":" + mm + ":" + rr) : (mm + ":" + rr)
    }

    HoverHandler { id: hudHover }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: root.compactHud ? 10 : 14
        anchors.rightMargin: root.compactHud ? 10 : 14
        anchors.topMargin: 7
        anchors.bottomMargin: 7
        spacing: 3

        // Seek bar
        Slider {
            id: seekBar
            Layout.fillWidth: true
            Layout.preferredHeight: 16
            from: 0
            to: root.player && root.player.duration > 0 ? root.player.duration : 1
            value: pressed ? value : (root.player ? root.player.position : 0)
            onMoved: if (root.player) root.player.seekAbsolute(value)

            background: Rectangle {
                x: seekBar.leftPadding
                y: seekBar.topPadding + seekBar.availableHeight / 2 - 2
                width: seekBar.availableWidth
                height: 4
                radius: 2
                color: theme.surfaceHover

                Rectangle {
                    width: seekBar.visualPosition * parent.width
                    height: parent.height
                    radius: 2
                    color: theme.accent
                }
            }
            handle: Rectangle {
                x: seekBar.leftPadding + seekBar.visualPosition * (seekBar.availableWidth - width)
                y: seekBar.topPadding + seekBar.availableHeight / 2 - height / 2
                width: seekBar.hovered || seekBar.pressed ? 14 : 10
                height: width
                radius: width / 2
                color: theme.accent
                border.width: 2
                border.color: theme.foreground
                Behavior on width { NumberAnimation { duration: 100 } }
            }
        }

        // Transport controls row
        RowLayout {
            Layout.fillWidth: true
            spacing: root.compactHud ? 3 : 5

            RuneButton {
                compact: true
                ghost: true
                implicitWidth: 28
                implicitHeight: 28
                iconName: root.player && !root.player.paused ? "pause" : "play"
                iconSize: 13
                tooltip: "Play / pause (Space)"
                onClicked: if (root.player) root.player.togglePause()
            }

            RuneButton {
                visible: !root.ultraCompactHud
                compact: true
                ghost: true
                implicitWidth: root.compactHud ? 24 : 26
                implicitHeight: 26
                iconName: "skip-back"
                iconSize: 12
                tooltip: "Previous frame (,)"
                onClicked: if (root.player) root.player.stepFrameBackward()
            }
            RuneButton {
                visible: !root.ultraCompactHud
                compact: true
                ghost: true
                implicitWidth: root.compactHud ? 24 : 26
                implicitHeight: 26
                iconName: "skip-forward"
                iconSize: 12
                tooltip: "Next frame (.)"
                onClicked: if (root.player) root.player.stepFrameForward()
            }

            Text {
                Layout.leftMargin: root.compactHud ? 2 : 4
                font.pixelSize: 11
                font.family: theme.monoFont
                color: theme.foreground
                text: root.formatTime(root.player ? root.player.position : 0) + " / " +
                      root.formatTime(root.player ? root.player.duration : 0)
            }

            Item { Layout.fillWidth: true }

            // Volume
            RuneButton {
                compact: true
                ghost: true
                implicitWidth: 26
                implicitHeight: 26
                iconName: (root.player && root.player.muted) ? "volume-x" : "volume"
                iconSize: 13
                tooltip: "Mute (M)"
                onClicked: if (root.player) root.player.toggleMute()
            }
            Text {
                visible: !root.compactHud
                font.pixelSize: 11
                font.family: theme.monoFont
                color: theme.textSecondary
                text: (root.player ? Math.round(root.player.volume) : config.defaultVolume) + "%"
                Layout.preferredWidth: 36
                horizontalAlignment: Text.AlignRight
            }
            Slider {
                id: volSlider
                visible: !root.ultraCompactHud
                Layout.preferredWidth: root.compactHud ? 52 : 74
                Layout.preferredHeight: 16
                from: 0
                to: 130
                value: root.player ? root.player.volume : config.defaultVolume
                onMoved: if (root.player) root.player.setVolume(value)
                background: Rectangle {
                    x: volSlider.leftPadding
                    y: volSlider.topPadding + volSlider.availableHeight / 2 - 2
                    width: volSlider.availableWidth
                    height: 3
                    radius: 1.5
                    color: theme.surfaceHover
                    Rectangle {
                        width: volSlider.visualPosition * parent.width
                        height: parent.height
                        radius: 1.5
                        color: theme.foreground
                    }
                }
                handle: Rectangle {
                    x: volSlider.leftPadding + volSlider.visualPosition * (volSlider.availableWidth - width)
                    y: volSlider.topPadding + volSlider.availableHeight / 2 - height / 2
                    width: 10
                    height: 10
                    radius: 5
                    color: theme.foreground
                }
            }

            // Speed cycle
            RuneButton {
                compact: true
                ghost: true
                monospace: true
                text: (root.player ? root.player.speed.toFixed(2).replace(/\.00$/, "") : "1") + "x"
                tooltip: "Playback speed ([ / ])"
                onClicked: {
                    if (!root.player) return
                    const speeds = [0.5, 0.75, 1.0, 1.25, 1.5, 2.0]
                    let idx = speeds.findIndex(s => Math.abs(s - root.player.speed) < 0.05)
                    root.player.setSpeed(speeds[(idx + 1) % speeds.length])
                }
            }

            // Loop toggle (collapses to icon-only on narrow/50%-tiled windows)
            RuneButton {
                compact: true
                ghost: !(root.player && root.player.loop)
                active: root.player ? root.player.loop : config.loopVideo
                iconName: "repeat"
                iconSize: 12
                text: root.compactHud ? "" : "Loop"
                tooltip: "Toggle loop (L)"
                onClicked: {
                    if (root.player) {
                        root.player.setLoop(!root.player.loop)
                        config.loopVideo = root.player.loop
                    }
                }
            }

            // Fullscreen toggle
            RuneButton {
                compact: true
                ghost: true
                implicitWidth: 28
                implicitHeight: 28
                iconName: root.isFullscreen ? "minimize" : "maximize"
                iconSize: 13
                tooltip: root.isFullscreen ? "Exit fullscreen (Esc / F11)" : "Fullscreen (F11)"
                onClicked: root.toggleFullscreen()
            }
        }
    }
}
