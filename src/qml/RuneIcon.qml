import QtQuick

// Lightweight vector icon backed by the cached C++ IconImageProvider.
// Avoids per-hover QML SVG XML parsing and keeps GPU textures cached.
Image {
    id: root
    property string name: ""
    property int size: 14
    property color color: theme.foreground

    readonly property string hexColor: {
        const ch = (v) => Math.max(0, Math.min(255, Math.round(v * 255))).toString(16).padStart(2, "0")
        return ch(root.color.r) + ch(root.color.g) + ch(root.color.b)
    }

    readonly property int renderPx: Math.max(16, size * 2)

    width: size
    height: size
    smooth: true
    cache: true
    opacity: root.color.a
    fillMode: Image.PreserveAspectFit
    sourceSize: Qt.size(renderPx, renderPx)
    source: name.length > 0
            ? ("image://icon/" + root.name + "/" + root.renderPx + "/" + root.hexColor)
            : ""
}
