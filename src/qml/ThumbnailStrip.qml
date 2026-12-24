import QtQuick
import QtQuick.Controls

// Auto-hiding bottom filmstrip showing thumbnails of files in the current folder.
// Pin keeps it always visible; B permanently hides/shows it.
Item {
    id: root
    height: config.filmstripHeight

    property bool revealed: false
    property bool selectingFromStrip: false
    readonly property bool permanentlyHidden: !config.showFilmstrip || backend.totalCount === 0
    readonly property bool interacting: panelShield.containsMouse
                                        || stripMouse.containsMouse || stripMouse.pressed
                                        || stripScrollBar.hovered || stripScrollBar.pressed
                                        || pinBtn.hovered || pinBtn.down
                                        || hideBtn.hovered || hideBtn.down
    readonly property bool shouldShow: !permanentlyHidden && (config.filmstripPinned || revealed || interacting)

    onInteractingChanged: {
        if (interacting) {
            hideTimer.stop()
            leaveHideTimer.stop()
        } else if (!config.filmstripPinned) {
            hideTimer.stop()
            leaveHideTimer.restart()
        }
    }

    function scrollStripBy(deltaPx) {
        const minX = stripList.originX
        const maxX = stripList.originX + Math.max(0, stripList.contentWidth - stripList.width)
        stripList.contentX = Math.max(minX, Math.min(maxX, stripList.contentX + deltaPx))
    }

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
            if (!root.interacting && !config.filmstripPinned)
                root.revealed = false
        }
    }

    Timer {
        id: leaveHideTimer
        interval: 450
        repeat: false
        onTriggered: {
            if (!root.interacting && !config.filmstripPinned)
                root.revealed = false
        }
    }

    Connections {
        target: backend
        function onFileNavigated() {
            if (backend.currentIndex >= 0)
                stripList.positionViewAtIndex(backend.currentIndex,
                                              root.selectingFromStrip ? ListView.Contain : ListView.Center)
        }
        function onActiveFileChanged() {
            if (backend.currentIndex >= 0)
                stripList.positionViewAtIndex(backend.currentIndex,
                                              root.selectingFromStrip ? ListView.Contain : ListView.Center)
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

        // Prevent clicks and wheel events in strip margins from leaking to MediaCanvas
        MouseArea {
            id: panelShield
            anchors.fill: parent
            hoverEnabled: true
            acceptedButtons: Qt.AllButtons
            onWheel: function(w) { w.accepted = true }
        }

        // Top 1px hairline border
        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            height: 1
            color: theme.borderSubtle
        }

        ListView {
            id: stripList
            anchors.fill: parent
            anchors.leftMargin: 10
            anchors.rightMargin: 42
            anchors.topMargin: 8
            anchors.bottomMargin: stripScrollBar.visible ? 14 : 8
            orientation: ListView.Horizontal
            spacing: 6
            clip: true
            model: backend.activeFolderModel
            currentIndex: backend.currentIndex
            cacheBuffer: 1200
            pixelAligned: true
            interactive: false
            highlightFollowsCurrentItem: false
            boundsBehavior: Flickable.StopAtBounds

            ScrollBar.horizontal: stripScrollBar

            onContentXChanged: {
                if (stripMouse.containsMouse && !stripMouse.dragged) {
                    stripMouse.hoveredIndex = stripList.indexAt(
                        stripMouse.mouseX + stripList.contentX,
                        stripMouse.mouseY + stripList.contentY)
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
                readonly property bool isHovered: index === stripMouse.hoveredIndex && !stripMouse.dragged
                width: Math.round(Math.max(68, stripList.height * 1.18))
                height: stripList.height
                radius: theme.controlRadius
                color: theme.canvasBackground
                border.width: isCurrent ? 2 : 1
                border.color: isCurrent ? theme.accent : (isHovered ? theme.borderStrong : theme.borderSubtle)
                clip: true

                Image {
                    anchors.fill: parent
                    anchors.margins: 2
                    source: thumbCard.thumbUrl
                    asynchronous: true
                    mipmap: true
                    smooth: true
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
                    width: typeTxt.implicitWidth + 10
                    height: 16
                    radius: 8
                    color: "#cc000000"

                    Text {
                        id: typeTxt
                        anchors.centerIn: parent
                        text: thumbCard.isVideo ? "▶" : "GIF"
                        font.pixelSize: 9
                        font.weight: Font.Bold
                        font.family: theme.monoFont
                        color: "#ffffff"
                    }
                }

                // Filename overlay bar on current or hovered card
                Rectangle {
                    visible: thumbCard.isCurrent || thumbCard.isHovered
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: 19
                    color: "#c8000000"

                    Text {
                        anchors.fill: parent
                        anchors.leftMargin: 5
                        anchors.rightMargin: 5
                        verticalAlignment: Text.AlignVCenter
                        text: thumbCard.fileName
                        font.pixelSize: 9
                        font.family: theme.uiFont
                        color: "#ffffff"
                        elide: Text.ElideMiddle
                    }
                }
            }
        }

        // Single desktop drag/click/wheel handler over the strip — avoids Flickable bounceback
        // and prevents grab-stealing conflicts with individual thumbnail MouseAreas.
        MouseArea {
            id: stripMouse
            anchors.fill: stripList
            hoverEnabled: true
            acceptedButtons: Qt.LeftButton
            preventStealing: true

            property real pressX: 0
            property real lastX: 0
            property bool dragged: false
            property int hoveredIndex: -1

            cursorShape: dragged
                         ? Qt.ClosedHandCursor
                         : (hoveredIndex >= 0 ? Qt.PointingHandCursor : Qt.OpenHandCursor)

            onPressed: function(mouse) {
                pressX = lastX = mouse.x
                dragged = false
                hideTimer.stop()
                leaveHideTimer.stop()
            }

            onPositionChanged: function(mouse) {
                if (!pressed) {
                    hoveredIndex = stripList.indexAt(mouse.x + stripList.contentX, mouse.y + stripList.contentY)
                    return
                }
                if (!dragged) {
                    if (Math.abs(mouse.x - pressX) > 5) {
                        dragged = true
                        lastX = mouse.x
                    }
                    return
                }
                const dx = mouse.x - lastX
                lastX = mouse.x
                root.scrollStripBy(-dx)
            }

            onReleased: function(mouse) {
                if (!dragged) {
                    const idx = stripList.indexAt(mouse.x + stripList.contentX, mouse.y + stripList.contentY)
                    if (idx >= 0) {
                        root.selectingFromStrip = true
                        backend.selectIndex(idx)
                        root.selectingFromStrip = false
                    }
                }
                dragged = false
                hoveredIndex = containsMouse
                               ? stripList.indexAt(mouse.x + stripList.contentX, mouse.y + stripList.contentY)
                               : -1
            }

            onCanceled: {
                dragged = false
                if (!containsMouse)
                    hoveredIndex = -1
            }

            onExited: {
                if (!pressed)
                    hoveredIndex = -1
            }

            onWheel: function(wheel) {
                const delta = wheel.angleDelta.y !== 0 ? wheel.angleDelta.y : wheel.angleDelta.x
                if (delta !== 0) {
                    root.scrollStripBy(-delta * 0.9)
                    wheel.accepted = true
                }
            }
        }

        // Non-overlapping horizontal scrollbar below thumbnails
        ScrollBar {
            id: stripScrollBar
            orientation: Qt.Horizontal
            anchors.left: stripList.left
            anchors.right: stripList.right
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 2
            height: 8
            visible: stripList.contentWidth > stripList.width + 1
            policy: ScrollBar.AlwaysOn
            hoverEnabled: true
            topPadding: 2
            bottomPadding: 2
            leftPadding: 0
            rightPadding: 0
            contentItem: Rectangle {
                implicitHeight: 4
                radius: 2
                color: stripScrollBar.pressed
                    ? theme.accent
                    : (stripScrollBar.hovered ? theme.textMuted : theme.borderStrong)
            }
            background: Rectangle {
                color: "transparent"
            }
        }

        // Right-edge pin & hide controls
        Column {
            anchors.right: parent.right
            anchors.rightMargin: 6
            anchors.verticalCenter: parent.verticalCenter
            spacing: 4

            RuneButton {
                id: pinBtn
                compact: true
                implicitWidth: 26
                implicitHeight: 26
                ghost: !config.filmstripPinned
                active: config.filmstripPinned
                iconName: config.filmstripPinned ? "pin-off" : "pin"
                iconSize: 13
                tooltip: config.filmstripPinned ? "Unpin filmstrip (auto-hide)" : "Pin filmstrip (stay open)"
                onClicked: config.filmstripPinned = !config.filmstripPinned
            }
            RuneButton {
                id: hideBtn
                compact: true
                implicitWidth: 26
                implicitHeight: 26
                ghost: true
                iconName: "x"
                iconSize: 13
                tooltip: "Hide filmstrip (" + config.keybind("toggle_filmstrip") + ")"
                onClicked: config.showFilmstrip = false
            }
        }
    }
}
