import QtQuick
import ImgDzk 1.0

Item {
    id: root
    clip: true

    property double zoom: 1.0
    property double panX: 0.0
    property double panY: 0.0
    property bool userTransformed: false
    property bool pendingAutoFit: false
    property string lastAutoScaleMode: config.autoScaleMode
    property bool cropMode: false
    property string lastLoadedPath: ""
    property string lastLoadedKind: "none"
    property bool animatedPaused: false
    property bool keepCursorVisible: false
    property bool cursorHidden: false

    Timer {
        id: cursorHideTimer
        interval: 1800
        repeat: false
        onTriggered: {
            if (root.isVideo && interactArea.containsMouse && !root.keepCursorVisible && !interactArea.pressed)
                root.cursorHidden = true
        }
    }

    function wakeCursor() {
        root.cursorHidden = false
        if (root.isVideo && interactArea.containsMouse && !root.keepCursorVisible)
            cursorHideTimer.restart()
        else
            cursorHideTimer.stop()
    }

    onIsVideoChanged: {
        root.cursorHidden = false
        cursorHideTimer.stop()
    }

    onKeepCursorVisibleChanged: {
        wakeCursor()
    }

    // Reference to lazily loaded MpvVideoItem (null until first video).
    property var videoItem: videoLoader.item

    signal toggleFullscreenRequested()
    signal videoOsd(string text)
    signal pointerMoved()
    signal cropApplied(int x, int y, int width, int height)
    signal cropCancelled()

    readonly property bool isVideo: backend.currentMediaKind === "video"
    readonly property bool isAnimated: backend.currentMediaKind === "animated" && !editor.dirty
    readonly property bool isStatic: backend.hasFile && !isVideo && !isAnimated

    readonly property int mediaWidth: {
        if (isVideo && videoItem && videoItem.videoWidth > 0) return videoItem.videoWidth
        if (isAnimated) return animImg.implicitWidth
        return staticImg.implicitWidth > 0 ? staticImg.implicitWidth : staticImg.sourceSize.width
    }
    readonly property int mediaHeight: {
        if (isVideo && videoItem && videoItem.videoHeight > 0) return videoItem.videoHeight
        if (isAnimated) return animImg.implicitHeight
        return staticImg.implicitHeight > 0 ? staticImg.implicitHeight : staticImg.sourceSize.height
    }

    // Subtle canvas background
    Rectangle {
        anchors.fill: parent
        color: theme.canvasBackground
    }

    // Empty state when no file is loaded
    Column {
        anchors.centerIn: parent
        visible: !backend.hasFile
        spacing: 14

        Rectangle {
            width: 56
            height: 56
            radius: Math.min(12, theme.radius + 4)
            color: theme.surfaceElevated
            border.width: 1
            border.color: theme.borderSubtle
            anchors.horizontalCenter: parent.horizontalCenter

            Text {
                anchors.centerIn: parent
                text: "◫"
                font.pixelSize: 24
                color: theme.accent
            }
        }

        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: backend.scanning
                  ? ("Scanning subfolders… (" + backend.scannedCount + " found)")
                  : "Drop images, videos, or a folder here"
            font.pixelSize: 15
            font.weight: Font.Medium
            color: theme.foreground
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            visible: !backend.scanning
            text: "Ctrl+O to open a file  ·  Ctrl+Shift+O for a folder  ·  ? for shortcuts"
            font.pixelSize: 12
            color: theme.textMuted
        }
        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 8

            RuneButton {
                visible: backend.scanning
                text: "Cancel"
                onClicked: backend.cancelScan()
            }
            RuneButton {
                visible: !backend.scanning
                text: "Open file"
                accent: true
                onClicked: backend.requestOpenFile()
            }
            RuneButton {
                visible: !backend.scanning
                text: "Open folder"
                onClicked: backend.requestOpenFolder()
            }
        }
    }

    // Compute auto-scale factor for current image/video and canvas size.
    function computeAutoScale(w, h) {
        if (w <= 0 || h <= 0 || root.width <= 0 || root.height <= 0)
            return 1.0
        const mode = config.autoScaleMode
        const rw = root.width / w
        const rh = root.height / h
        if (mode === "original") return 1.0
        if (mode === "fit_width") return rw
        if (mode === "fit_height") return rh
        if (mode === "fill") return Math.max(rw, rh)
        if (mode === "shrink_only") return Math.min(1.0, Math.min(rw, rh))
        return Math.min(rw, rh) // "fit"
    }

    function applyAutoFit() {
        if (root.isVideo) {
            root.zoom = 1.0
            root.panX = 0
            root.panY = 0
            root.userTransformed = false
            backend.setViewTransform(1.0, 0, 0, false)
            return
        }
        const w = root.mediaWidth
        const h = root.mediaHeight
        if (w <= 0 || h <= 0) return
        root.zoom = computeAutoScale(w, h)
        root.panX = 0
        if (config.autoScaleMode === "fit_width" && h * root.zoom > root.height) {
            root.panY = (h * root.zoom - root.height) / 2
        } else {
            root.panY = 0
        }
        root.userTransformed = false
        backend.setViewTransform(root.zoom, root.panX, root.panY, false)
    }

    function setActualSize() {
        root.zoom = 1.0
        root.panX = 0
        root.panY = 0
        root.userTransformed = true
        backend.setViewTransform(root.zoom, root.panX, root.panY, true)
    }

    function setFitWidth() {
        const w = root.mediaWidth
        const h = root.mediaHeight
        if (w <= 0 || h <= 0) return
        root.zoom = root.width / w
        root.panX = 0
        root.panY = (h * root.zoom > root.height) ? (h * root.zoom - root.height) / 2 : 0
        root.userTransformed = true
        backend.setViewTransform(root.zoom, root.panX, root.panY, true)
    }

    function zoomBy(factor, anchorX, anchorY) {
        if (!backend.hasFile || (!root.isVideo && root.mediaWidth <= 0)) return
        const oldZoom = root.zoom
        const minZoom = root.isVideo ? 0.25 : 0.05
        const maxZoom = root.isVideo ? 16.0 : 32.0
        const newZoom = Math.max(minZoom, Math.min(maxZoom, oldZoom * factor))
        if (Math.abs(newZoom - oldZoom) < 0.0001) return

        // Zoom toward cursor position (or center if omitted).
        const cx = (anchorX !== undefined) ? anchorX : root.width / 2
        const cy = (anchorY !== undefined) ? anchorY : root.height / 2
        const dx = cx - (root.width / 2 + root.panX)
        const dy = cy - (root.height / 2 + root.panY)
        const ratio = newZoom / oldZoom

        root.panX -= dx * (ratio - 1)
        root.panY -= dy * (ratio - 1)
        root.zoom = newZoom
        root.userTransformed = true
        backend.setViewTransform(root.zoom, root.panX, root.panY, true)
    }

    function panBy(dx, dy) {
        if (!backend.hasFile) return
        root.panX += dx
        root.panY += dy
        root.userTransformed = true
        backend.setViewTransform(root.zoom, root.panX, root.panY, true)
    }

    function syncAfterMediaLoaded() {
        if (!backend.hasFile) return
        const forceFit = root.pendingAutoFit
        root.pendingAutoFit = false
        const sameFile = (root.lastLoadedPath === backend.currentPath)
        if (forceFit) {
            root.lastLoadedPath = backend.currentPath
            root.lastLoadedKind = backend.currentMediaKind
            applyAutoFit()
        } else if (!sameFile) {
            root.lastLoadedPath = backend.currentPath
            root.lastLoadedKind = backend.currentMediaKind
            if (config.persistZoom && backend.hasUserTransform) {
                root.zoom = backend.zoom
                if (config.persistPan) {
                    root.panX = backend.panX
                    root.panY = backend.panY
                } else {
                    root.panX = 0
                    root.panY = 0
                }
                root.userTransformed = true
            } else {
                applyAutoFit()
            }
        } else if (!root.userTransformed) {
            applyAutoFit()
        }
    }

    onWidthChanged: if (backend.hasFile && !root.userTransformed) applyAutoFit()
    onHeightChanged: if (backend.hasFile && !root.userTransformed) applyAutoFit()

    Connections {
        target: config
        function onChanged() {
            if (config.autoScaleMode !== root.lastAutoScaleMode) {
                root.lastAutoScaleMode = config.autoScaleMode
                if (backend.hasFile && !root.userTransformed)
                    root.applyAutoFit()
            }
        }
    }

    // Reload video when active file changes
    Connections {
        target: backend
        function onResetViewRequested() {
            root.userTransformed = false
            root.pendingAutoFit = true
            if (root.isVideo) {
                root.pendingAutoFit = false
                root.applyAutoFit()
            } else if (root.isAnimated && animImg.status === AnimatedImage.Ready && root.lastLoadedPath === backend.currentPath) {
                root.pendingAutoFit = false
                root.applyAutoFit()
            } else if (root.isStatic && staticImg.status === Image.Ready && root.lastLoadedPath === backend.currentPath) {
                root.pendingAutoFit = false
                root.applyAutoFit()
            }
        }
        function onActiveFileChanged() {
            root.cropMode = false
            root.animatedPaused = false
            if (backend.currentMediaKind === "video") {
                if (videoLoader.item && videoLoader.item.source !== backend.currentPath) {
                    videoLoader.item.hwdec = config.hwdec
                    videoLoader.item.loop = config.loopVideo
                    videoLoader.item.volume = config.defaultVolume
                    videoLoader.item.loadFile(backend.currentPath, config.autoPlay)
                }
                root.lastLoadedPath = backend.currentPath
                root.zoom = 1.0
                root.panX = 0
                root.panY = 0
                root.userTransformed = false
            } else {
                if (videoLoader.item) {
                    videoLoader.item.unload()
                }
            }
        }
    }

    // Viewport-clamped GPU-tiled checkerboard behind transparent images.
    // Clamped to the visible window intersection so deep zoom never allocates
    // an oversized surface or repaints on the CPU.
    Image {
        x: Math.max(0, mediaStage.x)
        y: Math.max(0, mediaStage.y)
        width: Math.max(0, Math.min(root.width, mediaStage.x + mediaStage.width) - x)
        height: Math.max(0, Math.min(root.height, mediaStage.y + mediaStage.height) - y)
        visible: config.checkerboard && backend.hasFile && !root.isVideo && width > 0 && height > 0
        fillMode: Image.Tile
        smooth: false
        sourceSize: Qt.size(20, 20)
        source: theme.light
                ? "data:image/svg+xml;utf8,<svg xmlns='http://www.w3.org/2000/svg' width='20' height='20'><rect width='20' height='20' fill='%23e8e8ec'/><rect width='10' height='10' fill='%23d4d4da'/><rect x='10' y='10' width='10' height='10' fill='%23d4d4da'/></svg>"
                : "data:image/svg+xml;utf8,<svg xmlns='http://www.w3.org/2000/svg' width='20' height='20'><rect width='20' height='20' fill='%231c1c20'/><rect width='10' height='10' fill='%2326262c'/><rect x='10' y='10' width='10' height='10' fill='%2326262c'/></svg>"
    }

    // Transformed viewport container for images (image + crop overlay)
    Item {
        id: mediaStage
        visible: backend.hasFile && !root.isVideo
        width: Math.max(1, root.mediaWidth * root.zoom)
        height: Math.max(1, root.mediaHeight * root.zoom)
        x: (root.width - width) / 2 + root.panX
        y: (root.height - height) / 2 + root.panY

        // Static Image (backed by C++ async LRU provider + native codecs)
        Image {
            id: staticImg
            anchors.fill: parent
            visible: root.isStatic
            source: root.isStatic ? backend.currentImageUrl : ""
            asynchronous: true
            cache: false
            fillMode: Image.PreserveAspectFit
            mipmap: true
            smooth: root.zoom < config.pixelatedZoomThreshold

            onStatusChanged: {
                if (status === Image.Ready) {
                    root.syncAfterMediaLoaded()
                    backend.refreshHistogram()
                }
            }
        }

        // Animated GIF / WebP / APNG
        AnimatedImage {
            id: animImg
            anchors.fill: parent
            visible: root.isAnimated
            source: root.isAnimated ? backend.currentFileUrl : ""
            playing: root.isAnimated && !root.animatedPaused
            fillMode: Image.PreserveAspectFit
            smooth: root.zoom < config.pixelatedZoomThreshold
            cache: false

            onStatusChanged: {
                if (status === AnimatedImage.Ready) {
                    root.syncAfterMediaLoaded()
                }
            }
            onSourceChanged: {
                if (status === AnimatedImage.Ready && source.toString().length > 0) {
                    root.syncAfterMediaLoaded()
                }
            }
        }

        // Error state for unreadable images
        Rectangle {
            anchors.centerIn: parent
            visible: root.isStatic && staticImg.status === Image.Error
            width: 300
            height: 76
            radius: Math.min(6, theme.radius)
            color: theme.surfaceElevated
            border.width: 1
            border.color: theme.danger

            Column {
                anchors.centerIn: parent
                spacing: 4
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: "Could not decode image"
                    font.pixelSize: 13
                    font.weight: Font.Medium
                    color: theme.danger
                }
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: backend.currentFileName
                    font.pixelSize: 11
                    color: theme.textMuted
                    elide: Text.ElideMiddle
                    width: 260
                    horizontalAlignment: Text.AlignHCenter
                }
            }
        }

        // Interactive crop overlay aligned strictly to image coordinates
        CropOverlay {
            id: cropOverlay
            anchors.fill: parent
            visible: root.cropMode && root.isStatic && root.mediaWidth > 0
            imageWidth: root.mediaWidth
            imageHeight: root.mediaHeight
            zoom: root.zoom
            viewportX: -mediaStage.x
            viewportY: -mediaStage.y
            viewportW: root.width
            viewportH: root.height
            onApplyCrop: function(x, y, w, h) {
                root.cropMode = false
                root.cropApplied(x, y, w, h)
            }
            onCancelCrop: {
                root.cropMode = false
                root.cropCancelled()
            }
        }
    }

    // Capture wheel zoom (including Ctrl+Scroll) during crop mode without
    // intercepting clicks, drags, or hover cursors meant for CropOverlay.
    MouseArea {
        anchors.fill: parent
        z: 50
        visible: root.cropMode && backend.hasFile && !root.isVideo
        acceptedButtons: Qt.NoButton
        hoverEnabled: false
        onWheel: function(wheel) {
            if (wheel.angleDelta.y === 0) return
            const hasCtrl = (wheel.modifiers & Qt.ControlModifier) !== 0
            if (hasCtrl || config.wheelAction === "zoom") {
                const steps = Math.max(-3.0, Math.min(3.0, wheel.angleDelta.y / 120.0))
                const factor = Math.pow(config.zoomStepFactor, steps)
                root.zoomBy(factor, wheel.x, wheel.y)
                wheel.accepted = true
            }
        }
    }

    // Lazily instantiated libmpv OpenGL video surface (only loaded after first video!)
    // Uses GPU transform scaling so zooming keeps the FBO screen-sized and fast.
    Loader {
        id: videoLoader
        width: root.width
        height: root.height
        x: root.panX
        y: root.panY
        transformOrigin: Item.Center
        scale: root.zoom
        active: backend.hasLoadedVideo
        visible: root.isVideo
        sourceComponent: MpvVideoItem {
            id: mpvItem
            hwdec: config.hwdec
            loop: config.loopVideo
            volume: config.defaultVolume
            Component.onCompleted: {
                if (backend.currentMediaKind === "video" && backend.currentPath.length > 0) {
                    loadFile(backend.currentPath, config.autoPlay)
                }
            }
        }
    }

    // Video error pill
    Rectangle {
        anchors.centerIn: parent
        visible: root.isVideo && videoLoader.item && videoLoader.item.errorString.length > 0
        width: errText.implicitWidth + 32
        height: 44
        radius: Math.min(6, theme.radius)
        color: theme.surfaceElevated
        border.width: 1
        border.color: theme.danger

        Text {
            id: errText
            anchors.centerIn: parent
            text: videoLoader.item ? videoLoader.item.errorString : ""
            font.pixelSize: 12
            color: theme.danger
        }
    }

    // Mouse pan / wheel zoom / double-click handler
    MouseArea {
        id: interactArea
        anchors.fill: parent
        visible: backend.hasFile && !root.cropMode
        acceptedButtons: Qt.LeftButton
        hoverEnabled: true
        cursorShape: root.cursorHidden
                     ? Qt.BlankCursor
                     : (pressed ? Qt.ClosedHandCursor
                                : (root.isVideo ? (root.zoom > 1.01 ? Qt.OpenHandCursor : Qt.ArrowCursor)
                                                : Qt.OpenHandCursor))

        property real startX: 0
        property real startY: 0
        property real lastX: 0
        property real lastY: 0
        property bool dragged: false

        onContainsMouseChanged: {
            if (containsMouse) {
                root.wakeCursor()
            } else {
                root.cursorHidden = false
                cursorHideTimer.stop()
            }
        }

        onPressed: function(mouse) {
            root.wakeCursor()
            startX = lastX = mouse.x
            startY = lastY = mouse.y
            dragged = false
        }

        onPositionChanged: function(mouse) {
            root.wakeCursor()
            if (root.isVideo)
                root.pointerMoved()
            if (!pressed) return
            if (!dragged) {
                if (Math.hypot(mouse.x - startX, mouse.y - startY) > 4) {
                    dragged = true
                    lastX = mouse.x
                    lastY = mouse.y
                }
                return
            }
            root.panX += (mouse.x - lastX)
            root.panY += (mouse.y - lastY)
            lastX = mouse.x
            lastY = mouse.y
            root.userTransformed = true
        }

        onReleased: {
            if (dragged) {
                backend.setViewTransform(root.zoom, root.panX, root.panY, true)
            } else if (root.isVideo && videoLoader.item) {
                videoLoader.item.togglePause()
                root.videoOsd(videoLoader.item.paused ? "Paused" : "Playing")
            } else if (root.isAnimated) {
                root.animatedPaused = !root.animatedPaused
                root.videoOsd(root.animatedPaused ? "Paused" : "Playing")
            }
        }

        onDoubleClicked: {
            if (root.isVideo) {
                root.toggleFullscreenRequested()
            } else {
                const fit = root.computeAutoScale(root.mediaWidth, root.mediaHeight)
                if (Math.abs(root.zoom - fit) < 0.05) {
                    root.setActualSize()
                } else {
                    root.applyAutoFit()
                }
            }
        }

        onWheel: function(wheel) {
            root.wakeCursor()
            if (wheel.angleDelta.y === 0) return
            const steps = Math.max(-3.0, Math.min(3.0, wheel.angleDelta.y / 120.0))
            const hasCtrl = (wheel.modifiers & Qt.ControlModifier) !== 0
            if (root.isVideo) {
                if (hasCtrl) {
                    const vFactor = Math.pow(config.zoomStepFactor, steps)
                    root.zoomBy(vFactor, wheel.x, wheel.y)
                    root.videoOsd(Math.round(root.zoom * 100) + "%")
                } else if (videoLoader.item) {
                    const delta = wheel.angleDelta.y > 0 ? config.volumeStep : -config.volumeStep
                    videoLoader.item.adjustVolume(delta)
                    root.videoOsd("Volume " + Math.round(videoLoader.item.volume) + "%")
                }
                return
            }
            if (!hasCtrl && config.wheelAction === "navigate") {
                if (wheel.angleDelta.y > 0) backend.prevFile()
                else if (wheel.angleDelta.y < 0) backend.nextFile()
                return
            }
            const factor = Math.pow(config.zoomStepFactor, steps)
            root.zoomBy(factor, wheel.x, wheel.y)
        }
    }
}
