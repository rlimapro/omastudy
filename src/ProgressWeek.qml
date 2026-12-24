import QtQuick

// The streak's last seven days, Duolingo-style: a lit flame for a day studied,
// ice for one a freeze saved, a cross for one missed.
Row {
    id: strip
    property real cell: Ui.px(28)
    readonly property var days: backend.progress.week || []
    readonly property color flame: "#ff9632"
    readonly property color ice: "#6cc4ff"
    spacing: Math.max(Ui.px(4), (width - 7 * cell) / 6)
    Repeater {
        model: strip.days
        delegate: Column {
            id: day
            required property var modelData
            readonly property string status: modelData.status || "pending"
            readonly property color ink: status === "studied" ? strip.flame : status === "frozen" ? strip.ice
                                       : status === "missed" ? roles.danger : roles.textMuted
            spacing: Ui.px(5)
            Accessible.role: Accessible.StaticText
            Accessible.name: modelData.letter + ", " + status
            Rectangle {
                width: strip.cell
                height: strip.cell
                radius: width / 2
                color: day.status === "studied" || day.status === "frozen" ? Qt.alpha(day.ink, .18)
                     : day.status === "missed" ? Qt.alpha(roles.danger, .1) : Qt.alpha(roles.text, .05)
                border.width: day.modelData.today ? 2 : 0
                border.color: day.status === "studied" ? strip.flame : Qt.alpha(roles.text, .35)
                Icon {
                    anchors.centerIn: parent
                    glyph: day.status === "studied" ? G.fire : day.status === "frozen" ? G.freeze : day.status === "missed" ? G.close : ""
                    size: Math.round(strip.cell * .55)
                    color: day.ink
                }
                Rectangle {
                    visible: day.status === "rest" || day.status === "pending"
                    anchors.centerIn: parent
                    width: day.status === "rest" ? Math.round(strip.cell * .3) : Ui.px(4)
                    height: day.status === "rest" ? 2 : Ui.px(4)
                    radius: height / 2
                    color: Qt.alpha(roles.text, .3)
                }
            }
            AppText {
                anchors.horizontalCenter: parent.horizontalCenter
                text: day.modelData.letter
                font.pixelSize: Ui.caption
                font.weight: day.modelData.today ? Font.Bold : Font.Normal
                muted: !day.modelData.today
            }
        }
    }
}
