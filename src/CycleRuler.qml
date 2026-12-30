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
                // Today's turns are half lit; the ones ahead are only a trace.
                radius: Ui.px(2)
                clip: true
                color: modelData.state === "today" ? Qt.alpha(roles.accent, .35) : Qt.alpha(roles.text, .1)
                Rectangle {
                    visible: segment.modelData.state !== "skipped"
                    radius: parent.radius
                    width: parent.width * segment.done
                    height: parent.height
                    color: roles.accent
                }
                Rectangle { visible: segment.modelData.turn === ruler.selected && ruler.selected > 0; anchors.fill: parent; anchors.margins: -2; radius: Ui.px(3); color: "transparent"; border.width: 2; border.color: roles.text }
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
                HoverHandler { onHoveredChanged: ruler.hoveredText = hovered ? segment.modelData.subject + ({ bet: " · " + qsTr("bet"), high: " · " + qsTr("likely"), medium: " · " + qsTr("likely"), low: " · " + qsTr("likely") }[backend.outsideOf(segment.modelData.subject)] || "") : "" }
            }
        }
    }
    TapHandler { onTapped: ruler.clicked() }
}
