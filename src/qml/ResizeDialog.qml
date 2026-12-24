import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: root
    anchors.centerIn: Overlay.overlay
    modal: true
    padding: 18
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    property int origW: 1
    property int origH: 1
    property bool lockAspect: true
    signal applyResize(int w, int h)

    onOpened: {
        origW = Math.max(1, metadata.overview.width || editor.imageWidth || 100)
        origH = Math.max(1, metadata.overview.height || editor.imageHeight || 100)
        wInput.text = "" + origW
        hInput.text = "" + origH
        wInput.forceActiveFocus()
    }

    Overlay.modal: Rectangle {
        color: Qt.rgba(0, 0, 0, theme.light ? 0.28 : 0.52)
    }

    background: Rectangle {
        color: theme.surfaceElevated
        border.width: 1
        border.color: theme.borderStrong
        radius: theme.panelRadius
    }

    contentItem: ColumnLayout {
        implicitWidth: 296
        spacing: 12

        Text {
            text: "Resize image"
            font.pixelSize: 15
            font.family: theme.uiFont
            font.weight: Font.DemiBold
            color: theme.foreground
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Text { text: "Width"; font.pixelSize: 12; font.family: theme.uiFont; color: theme.textSecondary; Layout.preferredWidth: 50 }
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 32
                radius: theme.controlRadius
                color: theme.surfaceRecessed
                border.width: 1
                border.color: wInput.activeFocus ? theme.accent : theme.borderSubtle

                TextInput {
                    id: wInput
                    anchors.fill: parent
                    anchors.leftMargin: 9
                    anchors.rightMargin: 9
                    verticalAlignment: TextInput.AlignVCenter
                    font.pixelSize: 12
                    font.family: theme.monoFont
                    color: theme.foreground
                    validator: IntValidator { bottom: 1; top: 16384 }
                    onTextEdited: {
                        if (root.lockAspect && root.origW > 0) {
                            const nw = parseInt(text) || 0
                            if (nw > 0) hInput.text = "" + Math.max(1, Math.round(nw * root.origH / root.origW))
                        }
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Text { text: "Height"; font.pixelSize: 12; font.family: theme.uiFont; color: theme.textSecondary; Layout.preferredWidth: 50 }
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 32
                radius: theme.controlRadius
                color: theme.surfaceRecessed
                border.width: 1
                border.color: hInput.activeFocus ? theme.accent : theme.borderSubtle

                TextInput {
                    id: hInput
                    anchors.fill: parent
                    anchors.leftMargin: 9
                    anchors.rightMargin: 9
                    verticalAlignment: TextInput.AlignVCenter
                    font.pixelSize: 12
                    font.family: theme.monoFont
                    color: theme.foreground
                    validator: IntValidator { bottom: 1; top: 16384 }
                    onTextEdited: {
                        if (root.lockAspect && root.origH > 0) {
                            const nh = parseInt(text) || 0
                            if (nh > 0) wInput.text = "" + Math.max(1, Math.round(nh * root.origW / root.origH))
                        }
                    }
                }
            }
        }

        RuneToggle {
            Layout.fillWidth: true
            label: "Maintain aspect ratio"
            checked: root.lockAspect
            onToggled: function(v) { root.lockAspect = v }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 4
            spacing: 8
            Item { Layout.fillWidth: true }
            RuneButton { text: "Cancel"; ghost: true; onClicked: root.close() }
            RuneButton {
                text: "Resize"
                accent: true
                onClicked: {
                    const nw = parseInt(wInput.text) || root.origW
                    const nh = parseInt(hInput.text) || root.origH
                    root.applyResize(nw, nh)
                    root.close()
                }
            }
        }
    }
}
