import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Sleek floating bottom playback bar for libmpv videos.
Rectangle {
    id: root
    property var player: null
    property bool active: false
    property bool isFullscreen: false
    property bool revealed: false
    property bool hovered: hudHover.hovered
    readonly property bool interacting: hudHover.hovered || seekBar.pressed || volSlider.pressed
    readonly property bool shouldShow: active && (revealed || interacting)

    signal toggleFullscreen()

    implicitHeight: 58
    visible: active && opacity > 0.01
    enabled: shouldShow
    opacity: shouldShow ? 1.0 : 0.0
    transform: Translate {
        y: root.shouldShow ? 0 : 12
        Behavior on y { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
    }
    Behavior on opacity { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }

    radius: Math.min(8, theme.radius + 2)
    color: Qt.rgba(theme.surfaceElevated.r, theme.surfaceElevated.g, theme.surfaceElevated.b, 0.92)
    border.width: 1
    border.color: theme.borderStrong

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
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        anchors.topMargin: 6
        anchors.bottomMargin: 6
        spacing: 2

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
                width: seekBar.hovered || seekBar.pressed ? 12 : 8
                height: width
                radius: width / 2
                color: theme.accent
                Behavior on width { NumberAnimation { duration: 100 } }
            }
        }

        // Transport controls row
        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            RuneButton {
                compact: true
                ghost: true
                implicitWidth: 28
                text: root.player && !root.player.paused ? "❚❚" : "▶"
                tooltip: "Play / pause (Space)"
                onClicked: if (root.player) root.player.togglePause()
            }

            RuneButton {
                compact: true
                ghost: true
                implicitWidth: 24
                text: "‹"
                tooltip: "Previous frame (,)"
                onClicked: if (root.player) root.player.stepFrameBackward()
            }
            RuneButton {
                compact: true
                ghost: true
                implicitWidth: 24
                text: "›"
                tooltip: "Next frame (.)"
                onClicked: if (root.player) root.player.stepFrameForward()
            }

            Text {
                font.pixelSize: 11
                font.family: "monospace"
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
                text: (root.player && root.player.muted) ? "✕" : "♪"
                tooltip: "Mute (M)"
                onClicked: if (root.player) root.player.toggleMute()
            }
            Text {
                font.pixelSize: 11
                font.family: "monospace"
                color: theme.textSecondary
                text: (root.player ? Math.round(root.player.volume) : config.defaultVolume) + "%"
                Layout.preferredWidth: 34
                horizontalAlignment: Text.AlignRight
            }
            Slider {
                id: volSlider
                Layout.preferredWidth: 72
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

            // Loop toggle
            RuneButton {
                compact: true
                ghost: !(root.player && root.player.loop)
                active: root.player ? root.player.loop : config.loopVideo
                text: "Loop"
                tooltip: "Toggle loop (L)"
                onClicked: {
                    if (root.player) {
                        root.player.setLoop(!root.player.loop)
                        config.loopVideo = root.player.loop
                    }
                }
            }

            // Fullscreen toggle (pure QML corner brackets icon)
            RuneButton {
                id: fsBtn
                compact: true
                ghost: true
                implicitWidth: 28
                tooltip: root.isFullscreen ? "Exit fullscreen (Esc / F11)" : "Fullscreen (F11)"
                onClicked: root.toggleFullscreen()

                Item {
                    anchors.centerIn: parent
                    width: 12
                    height: 12
                    readonly property color strokeColor: fsBtn.hovered ? theme.foreground : theme.textSecondary

                    // Top-left bracket
                    Rectangle { x: root.isFullscreen ? 2 : 0; y: root.isFullscreen ? 2 : 0; width: 4; height: 1.5; color: parent.strokeColor }
                    Rectangle { x: root.isFullscreen ? 2 : 0; y: root.isFullscreen ? 2 : 0; width: 1.5; height: 4; color: parent.strokeColor }
                    // Top-right bracket
                    Rectangle { x: root.isFullscreen ? 6 : 8; y: root.isFullscreen ? 2 : 0; width: 4; height: 1.5; color: parent.strokeColor }
                    Rectangle { x: root.isFullscreen ? 8.5 : 10.5; y: root.isFullscreen ? 2 : 0; width: 1.5; height: 4; color: parent.strokeColor }
                    // Bottom-left bracket
                    Rectangle { x: root.isFullscreen ? 2 : 0; y: root.isFullscreen ? 8.5 : 10.5; width: 4; height: 1.5; color: parent.strokeColor }
                    Rectangle { x: root.isFullscreen ? 2 : 0; y: root.isFullscreen ? 6 : 8; width: 1.5; height: 4; color: parent.strokeColor }
                    // Bottom-right bracket
                    Rectangle { x: root.isFullscreen ? 6 : 8; y: root.isFullscreen ? 8.5 : 10.5; width: 4; height: 1.5; color: parent.strokeColor }
                    Rectangle { x: root.isFullscreen ? 8.5 : 10.5; y: root.isFullscreen ? 6 : 8; width: 1.5; height: 4; color: parent.strokeColor }
                }
            }
        }
    }
}
