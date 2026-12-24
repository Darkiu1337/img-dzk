import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: root
    anchors.centerIn: Overlay.overlay
    modal: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    padding: 0

    Overlay.modal: Rectangle {
        color: Qt.rgba(0, 0, 0, theme.light ? 0.28 : 0.52)
    }

    background: Rectangle {
        color: theme.surface
        border.width: 1
        border.color: theme.borderStrong
        radius: theme.panelRadius
    }

    contentItem: ColumnLayout {
        implicitWidth: 640
        spacing: 0

        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 46
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 18
                anchors.rightMargin: 12
                Text {
                    Layout.fillWidth: true
                    text: "Keyboard shortcuts"
                    font.pixelSize: 15
                    font.family: theme.uiFont
                    font.weight: Font.DemiBold
                    color: theme.foreground
                }
                RuneButton { compact: true; ghost: true; implicitWidth: 28; implicitHeight: 28; iconName: "x"; iconSize: 14; onClicked: root.close() }
            }
            Rectangle {
                anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
                height: 1; color: theme.borderSubtle
            }
        }

        GridLayout {
            Layout.fillWidth: true
            Layout.margins: 18
            columns: 2
            columnSpacing: 28
            rowSpacing: 8

            Repeater {
                model: [
                    { k: config.keybind("prev_file") + " / " + config.keybind("next_file"), d: "Previous / next file" },
                    { k: "Arrows", d: "Pan image · Seek/volume on video" },
                    { k: "Wheel / + / -", d: "Zoom toward cursor" },
                    { k: config.keybind("toggle_persist_zoom"), d: "Toggle zoom & pan lock" },
                    { k: config.keybind("zoom_fit") + " / " + config.keybind("zoom_original"), d: "Fit / actual size (100%)" },
                    { k: config.keybind("zoom_fit_width"), d: "Fit to width (comics)" },
                    { k: config.keybind("crop"), d: "Crop image" },
                    { k: config.keybind("rotate_cw") + " / " + config.keybind("rotate_ccw"), d: "Rotate 90° CW / CCW" },
                    { k: config.keybind("flip_h") + " / " + config.keybind("flip_v"), d: "Flip horizontal / vertical" },
                    { k: config.keybind("save") + " / " + config.keybind("save_as"), d: "Save / Save as" },
                    { k: config.keybind("undo") + " / " + config.keybind("redo"), d: "Undo / redo edit" },
                    { k: config.keybind("copy_image"), d: "Copy image to clipboard" },
                    { k: config.keybind("toggle_info"), d: "Toggle info sidebar" },
                    { k: config.keybind("toggle_tree"), d: "Toggle folder tree" },
                    { k: config.keybind("toggle_filmstrip"), d: "Toggle bottom filmstrip" },
                    { k: config.keybind("play_pause") + " / " + config.keybind("mute"), d: "Play/pause · Mute video" },
                    { k: config.keybind("frame_prev") + " / " + config.keybind("frame_next"), d: "Step video frame" },
                    { k: config.keybind("toggle_loop"), d: "Toggle video loop" },
                    { k: config.keybind("next_tab") + " / " + config.keybind("close_tab"), d: "Switch / close folder tab" },
                    { k: config.keybind("settings"), d: "Open settings" }
                ]
                delegate: RowLayout {
                    required property var modelData
                    Layout.fillWidth: true
                    spacing: 10
                    Text {
                        Layout.fillWidth: true
                        text: modelData.d
                        font.pixelSize: 12
                        font.family: theme.uiFont
                        color: theme.textSecondary
                        elide: Text.ElideRight
                    }
                    RuneBadge { text: modelData.k }
                }
            }
        }
    }
}
