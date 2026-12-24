import QtQuick

Item {
    id: root
    property int imageWidth: 1
    property int imageHeight: 1
    property double zoom: 1.0
    property real viewportX: 0
    property real viewportY: 0
    property real viewportW: width
    property real viewportH: height

    // Normalized crop box in image pixel coordinates
    property real cropX: 0
    property real cropY: 0
    property real cropW: 1
    property real cropH: 1
    property real lockedRatio: 0 // 0 = free

    signal applyCrop(int x, int y, int width, int height)
    signal cancelCrop()

    onVisibleChanged: {
        if (visible) {
            cropX = Math.round(imageWidth * 0.1)
            cropY = Math.round(imageHeight * 0.1)
            cropW = Math.max(1, Math.round(imageWidth * 0.8))
            cropH = Math.max(1, Math.round(imageHeight * 0.8))
            lockedRatio = 0
        }
    }

    readonly property real sx: cropX * zoom
    readonly property real sy: cropY * zoom
    readonly property real sw: cropW * zoom
    readonly property real sh: cropH * zoom

    function clampRect() {
        cropW = Math.max(8, Math.min(imageWidth, Math.round(cropW)))
        cropH = Math.max(8, Math.min(imageHeight, Math.round(cropH)))
        cropX = Math.max(0, Math.min(imageWidth - cropW, Math.round(cropX)))
        cropY = Math.max(0, Math.min(imageHeight - cropH, Math.round(cropY)))
    }

    function setAspect(ratio) {
        lockedRatio = ratio
        if (ratio <= 0) return
        let nw = imageWidth * 0.85
        let nh = nw / ratio
        if (nh > imageHeight * 0.85) {
            nh = imageHeight * 0.85
            nw = nh * ratio
        }
        cropW = Math.max(8, Math.round(nw))
        cropH = Math.max(8, Math.round(nh))
        cropX = Math.round((imageWidth - cropW) / 2)
        cropY = Math.round((imageHeight - cropH) / 2)
    }

    // Dimmed exterior mask (4 rects around crop box)
    Rectangle { x: 0; y: 0; width: parent.width; height: Math.max(0, root.sy); color: "#8c000000" }
    Rectangle { x: 0; y: root.sy + root.sh; width: parent.width; height: Math.max(0, parent.height - (root.sy + root.sh)); color: "#8c000000" }
    Rectangle { x: 0; y: root.sy; width: Math.max(0, root.sx); height: root.sh; color: "#8c000000" }
    Rectangle { x: root.sx + root.sw; y: root.sy; width: Math.max(0, parent.width - (root.sx + root.sw)); height: root.sh; color: "#8c000000" }

    // Crop selection box
    Rectangle {
        id: cropBox
        x: root.sx
        y: root.sy
        width: root.sw
        height: root.sh
        color: "transparent"
        border.width: 1.5
        border.color: theme.accent

        // Rule-of-thirds guides
        Rectangle { x: parent.width / 3; y: 0; width: 1; height: parent.height; color: "#55ffffff" }
        Rectangle { x: parent.width * 2 / 3; y: 0; width: 1; height: parent.height; color: "#55ffffff" }
        Rectangle { x: 0; y: parent.height / 3; width: parent.width; height: 1; color: "#55ffffff" }
        Rectangle { x: 0; y: parent.height * 2 / 3; width: parent.width; height: 1; color: "#55ffffff" }

        // Move drag area
        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.SizeAllCursor
            property real px: 0
            property real py: 0
            property real ox: 0
            property real oy: 0
            onPressed: function(m) {
                px = m.x + cropBox.x
                py = m.y + cropBox.y
                ox = root.cropX
                oy = root.cropY
            }
            onPositionChanged: function(m) {
                if (!pressed) return
                const dx = (m.x + cropBox.x - px) / root.zoom
                const dy = (m.y + cropBox.y - py) / root.zoom
                root.cropX = ox + dx
                root.cropY = oy + dy
                root.clampRect()
            }
        }

        // 4 corner resize handles
        Repeater {
            model: [
                { id: "tl", ax: 0, ay: 0, cur: Qt.SizeFDiagCursor },
                { id: "tr", ax: 1, ay: 0, cur: Qt.SizeBDiagCursor },
                { id: "bl", ax: 0, ay: 1, cur: Qt.SizeBDiagCursor },
                { id: "br", ax: 1, ay: 1, cur: Qt.SizeFDiagCursor }
            ]
            delegate: Rectangle {
                required property var modelData
                width: 12
                height: 12
                radius: 2
                color: theme.accent
                border.width: 1
                border.color: theme.accentForeground
                x: modelData.ax * cropBox.width - width / 2
                y: modelData.ay * cropBox.height - height / 2

                MouseArea {
                    anchors.fill: parent
                    anchors.margins: -4
                    cursorShape: modelData.cur
                    property real startGlobalX: 0
                    property real startGlobalY: 0
                    property real ox: 0
                    property real oy: 0
                    property real ow: 0
                    property real oh: 0
                    onPressed: function(m) {
                        const pt = mapToItem(root, m.x, m.y)
                        startGlobalX = pt.x
                        startGlobalY = pt.y
                        ox = root.cropX; oy = root.cropY
                        ow = root.cropW; oh = root.cropH
                    }
                    onPositionChanged: function(m) {
                        if (!pressed) return
                        const pt = mapToItem(root, m.x, m.y)
                        const dx = (pt.x - startGlobalX) / root.zoom
                        const dy = (pt.y - startGlobalY) / root.zoom
                        let nx = ox, ny = oy, nw = ow, nh = oh
                        if (modelData.ax === 0) { nx = ox + dx; nw = ow - dx } else { nw = ow + dx }
                        if (modelData.ay === 0) { ny = oy + dy; nh = oh - dy } else { nh = oh + dy }
                        if (root.lockedRatio > 0) {
                            nh = nw / root.lockedRatio
                            if (modelData.ay === 0) ny = oy + (oh - nh)
                        }
                        if (nw >= 8 && nh >= 8) {
                            root.cropX = Math.max(0, nx)
                            root.cropY = Math.max(0, ny)
                            root.cropW = Math.min(root.imageWidth - root.cropX, nw)
                            root.cropH = Math.min(root.imageHeight - root.cropY, nh)
                            root.clampRect()
                        }
                    }
                }
            }
        }
    }

    // Floating compact crop toolbar (clamped to the visible canvas viewport)
    Rectangle {
        width: toolbarRow.implicitWidth + 16
        height: 36
        x: Math.max(root.viewportX + 8,
                    Math.min(root.viewportX + root.viewportW - width - 8,
                             root.sx + (root.sw - width) / 2))
        y: Math.max(root.viewportY + 8,
                    Math.min(root.viewportY + root.viewportH - height - 8,
                             root.sy + root.sh + 10))
        radius: Math.min(6, theme.radius)
        color: theme.surfaceElevated
        border.width: 1
        border.color: theme.borderStrong

        Row {
            id: toolbarRow
            anchors.centerIn: parent
            spacing: 4

            RuneBadge {
                anchors.verticalCenter: parent.verticalCenter
                text: Math.round(root.cropW) + " × " + Math.round(root.cropH)
            }
            RuneButton { compact: true; ghost: root.lockedRatio !== 0; active: root.lockedRatio === 0; text: "Free"; onClicked: root.lockedRatio = 0 }
            RuneButton { compact: true; ghost: Math.abs(root.lockedRatio - 1) > 0.01; active: Math.abs(root.lockedRatio - 1) <= 0.01; text: "1:1"; onClicked: root.setAspect(1) }
            RuneButton { compact: true; ghost: Math.abs(root.lockedRatio - 4/3) > 0.01; active: Math.abs(root.lockedRatio - 4/3) <= 0.01; text: "4:3"; onClicked: root.setAspect(4/3) }
            RuneButton { compact: true; ghost: Math.abs(root.lockedRatio - 16/9) > 0.01; active: Math.abs(root.lockedRatio - 16/9) <= 0.01; text: "16:9"; onClicked: root.setAspect(16/9) }
            RuneButton { compact: true; ghost: Math.abs(root.lockedRatio - 3/2) > 0.01; active: Math.abs(root.lockedRatio - 3/2) <= 0.01; text: "3:2"; onClicked: root.setAspect(3/2) }
            RuneButton {
                compact: true
                ghost: true
                text: "Cancel"
                onClicked: root.cancelCrop()
            }
            RuneButton {
                compact: true
                accent: true
                text: "Apply"
                onClicked: root.applyCrop(Math.round(root.cropX), Math.round(root.cropY),
                                          Math.round(root.cropW), Math.round(root.cropH))
            }
        }
    }

    Shortcut {
        sequence: "Return"
        enabled: root.visible
        onActivated: root.applyCrop(Math.round(root.cropX), Math.round(root.cropY),
                                    Math.round(root.cropW), Math.round(root.cropH))
    }
    Shortcut {
        sequence: "Escape"
        enabled: root.visible
        onActivated: root.cancelCrop()
    }
}
