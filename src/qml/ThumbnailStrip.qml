import QtQuick

// Auto-hiding bottom filmstrip showing thumbnails of files in the current folder.
// Pin keeps it always visible; B permanently hides/shows it.
Item {
    id: root
    height: config.filmstripHeight

    property bool revealed: false
    readonly property bool permanentlyHidden: !config.showFilmstrip || backend.totalCount === 0
    readonly property bool shouldShow: !permanentlyHidden && (config.filmstripPinned || revealed || stripHover.hovered)

    function poke() {
        if (!config.showFilmstrip) return
        revealed = true
        leaveHideTimer.stop()
        if (!config.filmstripPinned)
            hideTimer.restart()
    }

    Timer {
        id: revealTimer
        interval: config.filmstripRevealDelayMs
        repeat: false
        onTriggered: {
            if (hotzoneHover.hovered && !root.permanentlyHidden)
                root.poke()
        }
    }

    Timer {
        id: hideTimer
        interval: config.filmstripAutoHideMs
        repeat: false
        onTriggered: {
            if (!stripHover.hovered && !config.filmstripPinned)
                root.revealed = false
        }
    }

    Timer {
        id: leaveHideTimer
        interval: 450
        repeat: false
        onTriggered: {
            if (!stripHover.hovered && !config.filmstripPinned)
                root.revealed = false
        }
    }

    Connections {
        target: backend
        function onFileNavigated() {
            if (backend.currentIndex >= 0)
                stripList.positionViewAtIndex(backend.currentIndex, ListView.Center)
        }
        function onActiveFileChanged() {
            if (backend.currentIndex >= 0)
                stripList.positionViewAtIndex(backend.currentIndex, ListView.Center)
        }
    }

    // Narrow bottom edge hover hotzone — requires dwelling briefly to avoid accidental pops
    Item {
        id: hotzone
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 8
        visible: !root.permanentlyHidden

        HoverHandler {
            id: hotzoneHover
            onHoveredChanged: {
                if (hovered && !root.shouldShow)
                    revealTimer.restart()
                else if (!hovered)
                    revealTimer.stop()
            }
        }
    }

    // Animated filmstrip bar
    Rectangle {
        id: panel
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: root.height
        color: Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, 0.94)
        opacity: root.shouldShow ? 1.0 : 0.0
        visible: opacity > 0.01
        transform: Translate {
            y: root.shouldShow ? 0 : 18
            Behavior on y { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
        }
        Behavior on opacity { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }

        // Top 1px hairline border
        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            height: 1
            color: theme.borderSubtle
        }

        HoverHandler {
            id: stripHover
            onHoveredChanged: {
                if (hovered) {
                    hideTimer.stop()
                    leaveHideTimer.stop()
                } else if (!config.filmstripPinned) {
                    hideTimer.stop()
                    leaveHideTimer.restart()
                }
            }
        }

        ListView {
            id: stripList
            anchors.fill: parent
            anchors.leftMargin: 10
            anchors.rightMargin: 42
            anchors.topMargin: 8
            anchors.bottomMargin: 8
            orientation: ListView.Horizontal
            spacing: 6
            clip: true
            model: backend.activeFolderModel
            currentIndex: backend.currentIndex
            cacheBuffer: 600
            boundsBehavior: Flickable.StopAtBounds

            WheelHandler {
                onWheel: function(event) {
                    const step = event.angleDelta.y !== 0 ? event.angleDelta.y : event.angleDelta.x
                    stripList.contentX = Math.max(0, Math.min(
                        Math.max(0, stripList.contentWidth - stripList.width),
                        stripList.contentX - step * 0.8))
                }
            }

            delegate: Rectangle {
                id: thumbCard
                required property int index
                required property string fileName
                required property string thumbUrl
                required property bool isVideo
                required property bool isAnimated

                readonly property bool isCurrent: index === backend.currentIndex
                width: Math.max(68, stripList.height * 1.18)
                height: stripList.height
                radius: Math.min(5, theme.radius)
                color: theme.canvasBackground
                border.width: isCurrent ? 2 : 1
                border.color: isCurrent ? theme.accent : (thumbMouse.containsMouse ? theme.borderStrong : theme.borderSubtle)
                clip: true

                Image {
                    anchors.fill: parent
                    anchors.margins: 2
                    source: thumbCard.thumbUrl
                    asynchronous: true
                    fillMode: Image.PreserveAspectCrop
                    sourceSize.width: 220
                    sourceSize.height: 165
                }

                // Subtle type pill for videos / GIFs
                Rectangle {
                    visible: thumbCard.isVideo || thumbCard.isAnimated
                    anchors.top: parent.top
                    anchors.right: parent.right
                    anchors.margins: 5
                    width: typeTxt.implicitWidth + 8
                    height: 15
                    radius: Math.min(3, theme.radius)
                    color: "#cc000000"

                    Text {
                        id: typeTxt
                        anchors.centerIn: parent
                        text: thumbCard.isVideo ? "▶" : "GIF"
                        font.pixelSize: 9
                        font.weight: Font.Bold
                        font.family: "monospace"
                        color: "#ffffff"
                    }
                }

                // Filename overlay bar on current or hovered card
                Rectangle {
                    visible: thumbCard.isCurrent || thumbMouse.containsMouse
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: 18
                    color: "#bb000000"

                    Text {
                        anchors.fill: parent
                        anchors.leftMargin: 4
                        anchors.rightMargin: 4
                        verticalAlignment: Text.AlignVCenter
                        text: thumbCard.fileName
                        font.pixelSize: 9
                        color: "#ffffff"
                        elide: Text.ElideMiddle
                    }
                }

                MouseArea {
                    id: thumbMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: backend.selectIndex(thumbCard.index)
                }
            }
        }

        // Right-edge pin & hide controls
        Column {
            anchors.right: parent.right
            anchors.rightMargin: 6
            anchors.verticalCenter: parent.verticalCenter
            spacing: 4

            RuneButton {
                compact: true
                implicitWidth: 26
                implicitHeight: 26
                ghost: !config.filmstripPinned
                active: config.filmstripPinned
                text: config.filmstripPinned ? "●" : "○"
                tooltip: config.filmstripPinned ? "Unpin filmstrip (auto-hide)" : "Pin filmstrip (stay open)"
                onClicked: config.filmstripPinned = !config.filmstripPinned
            }
            RuneButton {
                compact: true
                implicitWidth: 26
                implicitHeight: 26
                ghost: true
                text: "×"
                tooltip: "Hide filmstrip (" + config.keybind("toggle_filmstrip") + ")"
                onClicked: config.showFilmstrip = false
            }
        }
    }
}
