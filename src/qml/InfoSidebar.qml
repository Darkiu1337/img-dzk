import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    color: theme.surface
    clip: true

    property int activeTab: 0
    property string exifFilter: ""
    property bool searchFocused: exifSearch.activeFocus

    // Left 1px hairline border
    Rectangle {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 1
        color: theme.borderSubtle
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 1
        spacing: 0

        // Header + recessed segmented 4-tab bar
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 44
            color: theme.surface

            Rectangle {
                anchors.fill: parent
                anchors.leftMargin: 10
                anchors.rightMargin: 10
                anchors.topMargin: 7
                anchors.bottomMargin: 7
                radius: theme.controlRadius + 2
                color: theme.surfaceRecessed
                border.width: 1
                border.color: theme.borderSubtle

                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 3
                    spacing: 2

                    Repeater {
                        model: ["Overview", "EXIF", "Tags", "Streams"]
                        delegate: Rectangle {
                            id: segTab
                            required property int index
                            required property string modelData
                            readonly property bool selected: root.activeTab === index
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            radius: theme.controlRadius
                            color: selected
                                   ? theme.surfaceElevated
                                   : (segMouse.containsMouse ? theme.surfaceHover : "transparent")
                            border.width: selected ? 1 : 0
                            border.color: theme.borderSubtle

                            Text {
                                anchors.centerIn: parent
                                text: segTab.modelData
                                font.pixelSize: 11
                                font.family: theme.uiFont
                                font.weight: segTab.selected ? Font.DemiBold : Font.Medium
                                color: segTab.selected ? theme.foreground : theme.textMuted
                            }

                            MouseArea {
                                id: segMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.activeTab = segTab.index
                            }
                        }
                    }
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

        // Tab content stack
        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: root.activeTab

            // Tab 0: Overview + Histogram
            Item {
                Flickable {
                    anchors.fill: parent
                    contentWidth: width
                    contentHeight: ovCol.implicitHeight + 24
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds

                    ColumnLayout {
                        id: ovCol
                        x: 12
                        y: 12
                        width: parent.width - 24
                        spacing: 12

                        // RGB + Luminance histogram card
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 100
                            visible: config.showHistogram && metadata.hasHistogram
                            radius: theme.panelRadius - 2
                            color: theme.canvasBackground
                            border.width: 1
                            border.color: theme.borderSubtle

                            Canvas {
                                id: histCanvas
                                anchors.fill: parent
                                anchors.margins: 8

                                Connections {
                                    target: metadata
                                    function onChanged() { histCanvas.requestPaint() }
                                }
                                Connections {
                                    target: theme
                                    function onChanged() { histCanvas.requestPaint() }
                                }

                                onPaint: {
                                    const ctx = getContext("2d")
                                    ctx.clearRect(0, 0, width, height)

                                    // Subtle quarter vertical gridlines
                                    ctx.strokeStyle = theme.light ? "rgba(0,0,0,0.06)" : "rgba(255,255,255,0.05)"
                                    ctx.lineWidth = 1
                                    for (let g = 1; g <= 3; ++g) {
                                        const gx = Math.round(width * g / 4) + 0.5
                                        ctx.beginPath()
                                        ctx.moveTo(gx, 0)
                                        ctx.lineTo(gx, height)
                                        ctx.stroke()
                                    }

                                    const drawChannel = (arr, color) => {
                                        if (!arr || arr.length < 2) return
                                        ctx.beginPath()
                                        ctx.moveTo(0, height)
                                        const step = width / (arr.length - 1)
                                        for (let i = 0; i < arr.length; ++i) {
                                            const y = height - Math.min(1, arr[i]) * (height - 2)
                                            ctx.lineTo(i * step, y)
                                        }
                                        ctx.lineTo(width, height)
                                        ctx.closePath()
                                        ctx.fillStyle = color
                                        ctx.fill()
                                    }
                                    drawChannel(metadata.histR, "rgba(247, 118, 142, 0.35)")
                                    drawChannel(metadata.histG, "rgba(158, 206, 106, 0.35)")
                                    drawChannel(metadata.histB, "rgba(122, 162, 247, 0.35)")
                                    drawChannel(metadata.histL, theme.light ? "rgba(20, 20, 24, 0.25)" : "rgba(240, 240, 245, 0.28)")
                                }
                            }
                        }

                        // Overview key/value card
                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: ovGrid.implicitHeight + 8
                            radius: theme.panelRadius - 2
                            color: theme.surfaceElevated
                            border.width: 1
                            border.color: theme.borderSubtle

                            Column {
                                id: ovGrid
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.top: parent.top
                                anchors.margins: 4
                                spacing: 0

                                Repeater {
                                    model: [
                                        { k: "File", v: metadata.overview.fileName || "-" },
                                        { k: "Format", v: metadata.overview.format || "-" },
                                        { k: "Dimensions", v: metadata.overview.dimensions || "-" },
                                        { k: "Megapixels", v: metadata.overview.megapixels || "-" },
                                        { k: "Aspect", v: metadata.overview.aspectRatio || "-" },
                                        { k: "Size", v: metadata.overview.size || "-" },
                                        { k: "Color space", v: metadata.overview.colorSpace || "-" },
                                        { k: "Bit depth", v: metadata.overview.bitDepth || "-" },
                                        { k: "Modified", v: metadata.overview.modified || "-" },
                                        { k: "Created", v: metadata.overview.created || "-" },
                                        { k: "Permissions", v: metadata.overview.permissions || "-" }
                                    ]
                                    delegate: Item {
                                        required property int index
                                        required property var modelData
                                        width: ovGrid.width
                                        height: 26

                                        Rectangle {
                                            visible: index > 0
                                            anchors.left: parent.left
                                            anchors.right: parent.right
                                            anchors.leftMargin: 8
                                            anchors.rightMargin: 8
                                            anchors.top: parent.top
                                            height: 1
                                            color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.05)
                                        }

                                        RowLayout {
                                            anchors.fill: parent
                                            anchors.leftMargin: 8
                                            anchors.rightMargin: 8
                                            spacing: 8

                                            Text {
                                                Layout.preferredWidth: 82
                                                text: modelData.k
                                                font.pixelSize: 11
                                                font.family: theme.uiFont
                                                color: theme.textMuted
                                            }
                                            Text {
                                                Layout.fillWidth: true
                                                text: modelData.v
                                                font.pixelSize: 11
                                                font.family: theme.monoFont
                                                color: theme.foreground
                                                elide: Text.ElideMiddle
                                                horizontalAlignment: Text.AlignRight
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        // Quick copy / reveal actions
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6

                            RuneButton {
                                Layout.fillWidth: true
                                compact: true
                                iconName: "copy"
                                iconSize: 12
                                text: "Copy path"
                                onClicked: backend.copyFilePath()
                            }
                            RuneButton {
                                Layout.fillWidth: true
                                compact: true
                                iconName: "external-link"
                                iconSize: 12
                                text: "Open folder"
                                onClicked: backend.revealInFileManager()
                            }
                        }

                        // Full path card
                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: pathTxt.implicitHeight + 16
                            visible: backend.hasFile
                            radius: theme.panelRadius - 2
                            color: theme.canvasBackground
                            border.width: 1
                            border.color: theme.borderSubtle

                            Text {
                                id: pathTxt
                                anchors.fill: parent
                                anchors.margins: 8
                                text: backend.currentPath
                                font.pixelSize: 10
                                font.family: theme.monoFont
                                color: theme.textSecondary
                                wrapMode: Text.WrapAnywhere
                            }
                        }
                    }
                }
            }

            // Tab 1: EXIF / Camera
            Item {
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 8

                    // Hero camera summary strip
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: camCol.implicitHeight + 16
                        visible: metadata.cameraSummary && Object.keys(metadata.cameraSummary).length > 0
                        radius: theme.panelRadius - 2
                        color: theme.surfaceElevated
                        border.width: 1
                        border.color: theme.borderSubtle

                        Column {
                            id: camCol
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.margins: 9
                            spacing: 5

                            Text {
                                width: parent.width
                                visible: (metadata.cameraSummary.model || "").length > 0
                                text: ((metadata.cameraSummary.make || "") + " " + (metadata.cameraSummary.model || "")).trim()
                                font.pixelSize: 12
                                font.family: theme.uiFont
                                font.weight: Font.DemiBold
                                color: theme.foreground
                                elide: Text.ElideRight
                            }
                            Text {
                                width: parent.width
                                visible: (metadata.cameraSummary.lens || "").length > 0
                                text: metadata.cameraSummary.lens || ""
                                font.pixelSize: 11
                                font.family: theme.uiFont
                                color: theme.textSecondary
                                elide: Text.ElideRight
                            }
                            Flow {
                                width: parent.width
                                spacing: 4
                                Repeater {
                                    model: [
                                        metadata.cameraSummary.aperture || "",
                                        metadata.cameraSummary.shutter || "",
                                        metadata.cameraSummary.iso ? ("ISO " + metadata.cameraSummary.iso) : "",
                                        metadata.cameraSummary.focalLength || ""
                                    ].filter(s => s.length > 0)
                                    delegate: RuneBadge {
                                        required property string modelData
                                        text: modelData
                                        accent: true
                                    }
                                }
                            }
                            RuneButton {
                                visible: (metadata.cameraSummary.gps || "").length > 0
                                compact: true
                                ghost: true
                                monospace: true
                                iconName: "copy"
                                iconSize: 11
                                text: "GPS: " + (metadata.cameraSummary.gps || "")
                                onClicked: backend.copyText(metadata.cameraSummary.gps || "")
                            }
                        }
                    }

                    // Search filter with leading search icon
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 30
                        radius: theme.controlRadius
                        color: theme.surfaceRecessed
                        border.width: 1
                        border.color: exifSearch.activeFocus ? theme.accent : theme.borderSubtle

                        RuneIcon {
                            anchors.left: parent.left
                            anchors.leftMargin: 9
                            anchors.verticalCenter: parent.verticalCenter
                            name: "search"
                            size: 13
                            color: exifSearch.activeFocus ? theme.accent : theme.textMuted
                        }

                        TextInput {
                            id: exifSearch
                            anchors.fill: parent
                            anchors.leftMargin: 28
                            anchors.rightMargin: 8
                            verticalAlignment: TextInput.AlignVCenter
                            font.pixelSize: 12
                            font.family: theme.uiFont
                            color: theme.foreground
                            selectByMouse: true
                            onTextChanged: root.exifFilter = text.toLowerCase()

                            Text {
                                anchors.fill: parent
                                verticalAlignment: Text.AlignVCenter
                                visible: parent.text.length === 0
                                text: "Filter EXIF keys…"
                                font.pixelSize: 12
                                font.family: theme.uiFont
                                color: theme.textMuted
                            }
                        }
                    }

                    // EXIF list with dedicated non-overlapping scrollbar gutter
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        spacing: 4

                        ListView {
                            id: exifList
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            spacing: 3
                            model: (root.activeTab === 1 && config.showInfoSidebar)
                                   ? (metadata.exifEntries || []).filter(e =>
                                       root.exifFilter.length === 0
                                       || e.key.toLowerCase().indexOf(root.exifFilter) >= 0
                                       || e.value.toLowerCase().indexOf(root.exifFilter) >= 0)
                                   : []

                            ScrollBar.vertical: exifScrollBar

                            delegate: Rectangle {
                                required property var modelData
                                width: ListView.view.width
                                implicitHeight: kvCol.implicitHeight + 10
                                radius: theme.controlRadius
                                color: exifRowMouse.containsMouse ? theme.surfaceElevatedHover : theme.surfaceElevated
                                border.width: 1
                                border.color: theme.borderSubtle

                                Column {
                                    id: kvCol
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.top: parent.top
                                    anchors.margins: 6
                                    spacing: 1

                                    Text {
                                        width: parent.width
                                        text: modelData.key.replace(/^Exif\./, "")
                                        font.pixelSize: 10
                                        font.family: theme.uiFont
                                        color: theme.textMuted
                                        elide: Text.ElideLeft
                                    }
                                    Text {
                                        width: parent.width
                                        text: modelData.value
                                        font.pixelSize: 11
                                        font.family: theme.monoFont
                                        color: theme.foreground
                                        wrapMode: Text.WrapAnywhere
                                    }
                                }

                                MouseArea {
                                    id: exifRowMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: backend.copyText(modelData.value)
                                }
                            }

                            Text {
                                anchors.centerIn: parent
                                visible: parent.count === 0
                                text: "No EXIF metadata"
                                font.pixelSize: 12
                                font.family: theme.uiFont
                                color: theme.textMuted
                            }
                        }

                        ScrollBar {
                            id: exifScrollBar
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
                                color: exifScrollBar.pressed
                                    ? theme.accent
                                    : (exifScrollBar.hovered ? theme.textMuted : theme.borderStrong)
                            }
                            background: Rectangle {
                                color: "transparent"
                            }
                        }
                    }
                }
            }

            // Tab 2: Tags (IPTC, XMP, PNG text chunks)
            Item {
                Flickable {
                    anchors.fill: parent
                    contentWidth: width
                    contentHeight: tagCol.implicitHeight + 24
                    clip: true

                    ColumnLayout {
                        id: tagCol
                        x: 10
                        y: 10
                        width: parent.width - 20
                        spacing: 8

                        Repeater {
                            model: metadata.textChunks || []
                            delegate: Rectangle {
                                required property var modelData
                                Layout.fillWidth: true
                                implicitHeight: chunkInner.implicitHeight + 16
                                radius: theme.panelRadius - 2
                                color: theme.surfaceElevated
                                border.width: 1
                                border.color: theme.borderSubtle

                                ColumnLayout {
                                    id: chunkInner
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.top: parent.top
                                    anchors.margins: 8
                                    spacing: 4

                                    RowLayout {
                                        Layout.fillWidth: true
                                        RuneBadge { text: modelData.group || "PNG"; accent: true }
                                        Text {
                                            Layout.fillWidth: true
                                            text: modelData.key
                                            font.pixelSize: 11
                                            font.family: theme.uiFont
                                            font.weight: Font.DemiBold
                                            color: theme.foreground
                                            elide: Text.ElideRight
                                        }
                                        RuneButton {
                                            compact: true
                                            ghost: true
                                            iconName: "copy"
                                            iconSize: 11
                                            text: "Copy"
                                            onClicked: backend.copyText(modelData.value)
                                        }
                                    }

                                    Text {
                                        Layout.fillWidth: true
                                        text: modelData.value
                                        font.pixelSize: 11
                                        font.family: theme.monoFont
                                        color: theme.textSecondary
                                        wrapMode: Text.WrapAnywhere
                                    }
                                }
                            }
                        }

                        Repeater {
                            model: metadata.tagEntries || []
                            delegate: Rectangle {
                                required property var modelData
                                Layout.fillWidth: true
                                implicitHeight: iptcInner.implicitHeight + 14
                                radius: theme.controlRadius
                                color: theme.surfaceElevated
                                border.width: 1
                                border.color: theme.borderSubtle

                                Column {
                                    id: iptcInner
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.top: parent.top
                                    anchors.margins: 7
                                    spacing: 2

                                    Row {
                                        spacing: 6
                                        RuneBadge { text: modelData.group || "TAG" }
                                        Text {
                                            text: modelData.key
                                            font.pixelSize: 10
                                            font.family: theme.uiFont
                                            color: theme.textMuted
                                            anchors.verticalCenter: parent.verticalCenter
                                        }
                                    }
                                    Text {
                                        width: parent.width
                                        text: modelData.value
                                        font.pixelSize: 11
                                        font.family: theme.monoFont
                                        color: theme.foreground
                                        wrapMode: Text.WrapAnywhere
                                    }
                                }
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            Layout.topMargin: 24
                            horizontalAlignment: Text.AlignHCenter
                            visible: (metadata.textChunks || []).length === 0 && (metadata.tagEntries || []).length === 0
                            text: "No IPTC, XMP, or PNG text metadata"
                            font.pixelSize: 12
                            font.family: theme.uiFont
                            color: theme.textMuted
                        }
                    }
                }
            }

            // Tab 3: Media / Streams (videos & animations)
            Item {
                Flickable {
                    anchors.fill: parent
                    contentWidth: width
                    contentHeight: streamCol.implicitHeight + 24
                    clip: true

                    ColumnLayout {
                        id: streamCol
                        x: 10
                        y: 10
                        width: parent.width - 20
                        spacing: 8

                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: msCol.implicitHeight + 16
                            visible: metadata.mediaSummary && Object.keys(metadata.mediaSummary).length > 0
                            radius: theme.panelRadius - 2
                            color: theme.surfaceElevated
                            border.width: 1
                            border.color: theme.borderSubtle

                            Column {
                                id: msCol
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.top: parent.top
                                anchors.margins: 8
                                spacing: 5

                                Text {
                                    width: parent.width
                                    text: metadata.mediaSummary.container || "-"
                                    font.pixelSize: 12
                                    font.family: theme.uiFont
                                    font.weight: Font.DemiBold
                                    color: theme.foreground
                                    wrapMode: Text.Wrap
                                }
                                Text {
                                    visible: (metadata.mediaSummary.duration || "").length > 0
                                    text: "Duration: " + (metadata.mediaSummary.duration || "")
                                    font.pixelSize: 11
                                    font.family: theme.monoFont
                                    color: theme.textSecondary
                                }
                                Text {
                                    visible: (metadata.mediaSummary.bitrate || "").length > 0
                                    text: "Bitrate: " + (metadata.mediaSummary.bitrate || "")
                                    font.pixelSize: 11
                                    font.family: theme.monoFont
                                    color: theme.textSecondary
                                }
                                Text {
                                    visible: metadata.mediaSummary.frames !== undefined
                                    text: "Frames: " + (metadata.mediaSummary.frames || "")
                                    font.pixelSize: 11
                                    font.family: theme.monoFont
                                    color: theme.textSecondary
                                }
                            }
                        }

                        Repeater {
                            model: metadata.streams || []
                            delegate: Rectangle {
                                required property var modelData
                                Layout.fillWidth: true
                                implicitHeight: sCard.implicitHeight + 16
                                radius: theme.panelRadius - 2
                                color: theme.surfaceElevated
                                border.width: 1
                                border.color: theme.borderSubtle

                                Column {
                                    id: sCard
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.top: parent.top
                                    anchors.margins: 8
                                    spacing: 4

                                    Row {
                                        spacing: 6
                                        RuneBadge { text: modelData.type || "Stream"; accent: modelData.type === "Video" }
                                        Text {
                                            text: modelData.codec || ""
                                            font.pixelSize: 12
                                            font.weight: Font.DemiBold
                                            font.family: theme.monoFont
                                            color: theme.foreground
                                            anchors.verticalCenter: parent.verticalCenter
                                        }
                                    }
                                    Text {
                                        visible: (modelData.resolution || "").length > 0
                                        text: (modelData.resolution || "") + (modelData.fps ? ("  ·  " + modelData.fps) : "")
                                        font.pixelSize: 11
                                        font.family: theme.monoFont
                                        color: theme.textSecondary
                                    }
                                    Text {
                                        visible: (modelData.pixelFormat || "").length > 0
                                        text: "Pixel format: " + (modelData.pixelFormat || "")
                                        font.pixelSize: 11
                                        font.family: theme.uiFont
                                        color: theme.textMuted
                                    }
                                    Text {
                                        visible: (modelData.channels || "").length > 0
                                        text: (modelData.channels || "") + (modelData.sampleRate ? ("  ·  " + modelData.sampleRate) : "")
                                        font.pixelSize: 11
                                        font.family: theme.monoFont
                                        color: theme.textSecondary
                                    }
                                    Text {
                                        visible: (modelData.language || "").length > 0 || (modelData.title || "").length > 0
                                        text: [modelData.title || "", modelData.language || ""].filter(x => x.length > 0).join(" · ")
                                        font.pixelSize: 11
                                        font.family: theme.uiFont
                                        color: theme.textMuted
                                    }
                                }
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            Layout.topMargin: 24
                            horizontalAlignment: Text.AlignHCenter
                            visible: (metadata.streams || []).length === 0 && (!metadata.mediaSummary || Object.keys(metadata.mediaSummary).length === 0)
                            text: "No video or animation streams"
                            font.pixelSize: 12
                            font.family: theme.uiFont
                            color: theme.textMuted
                        }
                    }
                }
            }
        }
    }
}
