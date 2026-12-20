import QtQuick

// One segment per turn, as wide as its focuses.
Item {
    id: ruler
    property var segments: []
    property int selected: 0      // the turn under the list's cursor
    property int activeTurn: 0    // the one being studied, filled up to activeDone
    property real activeDone: 0
    property string hoveredText
    implicitHeight: Ui.px(8)
    signal clicked()

    readonly property int total: segments.reduce((sum, s) => sum + s.focuses, 0)
    readonly property real unit: total > 0 ? (width - 2 * (segments.length - 1)) / total : 0
    Accessible.role: Accessible.ProgressBar
    Accessible.name: backend.cycle.count || ""

    Row {
        spacing: 2
        Repeater {
            model: ruler.segments
            delegate: Rectangle {
                id: segment
                required property var modelData
                readonly property real done: modelData.state === "done" ? 1
                                             : modelData.turn === ruler.activeTurn && ruler.activeTurn ? Math.min(1, ruler.activeDone / modelData.focuses)
                                             : modelData.done / modelData.focuses
                width: ruler.unit * modelData.focuses
                height: ruler.height
                color: "transparent"
                border.width: modelData.turn === ruler.selected && ruler.selected ? 2 : 1
                border.color: modelData.turn === ruler.selected && ruler.selected ? roles.text
                              : modelData.state === "today" || done > 0 && modelData.state !== "skipped" ? roles.accent : roles.control
                Rectangle {
                    visible: segment.modelData.state !== "skipped"
                    width: parent.width * segment.done
                    height: parent.height
                    color: roles.accent
                    z: -1
                }
                // A skipped turn is struck through.
                Item {
                    visible: segment.modelData.state === "skipped"
                    anchors.fill: parent
                    clip: true
                    Rectangle {
                        anchors.centerIn: parent
                        width: Math.hypot(parent.width, parent.height)
                        height: 1
                        rotation: -Math.atan2(parent.height, parent.width) * 180 / Math.PI
                        color: roles.control
                        antialiasing: true
                    }
                }
                HoverHandler { onHoveredChanged: ruler.hoveredText = hovered ? segment.modelData.subject : "" }
            }
        }
    }
    TapHandler { onTapped: ruler.clicked() }
}
