import QtQuick
import QtQuick.Layouts

// The streak, as a card beside today's list: flame and days, the week, and
// the freezes held. Clicked, it opens Progress.
Card {
    id: card
    readonly property var p: backend.progress
    readonly property bool lit: !!p.litToday
    readonly property color flame: "#ff9632"
    hoverable: true
    padding: Ui.px(18)
    spacing: Ui.px(14)
    color: lit ? Qt.tint(Ui.raised, Qt.alpha(flame, hovered ? .12 : .08)) : hovered ? Qt.tint(Ui.raised, Ui.hover) : Ui.raised
    border.color: lit ? Qt.alpha(flame, .3) : Ui.line
    Accessible.role: Accessible.Button
    Accessible.name: qsTr("Streak: %Ln days", "", p.streakDays || 0)

    RowLayout {
        Layout.fillWidth: true
        spacing: Ui.px(10)
        Icon { glyph: G.fire; size: Ui.px(30); color: card.lit ? card.flame : roles.textMuted }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            AppText {
                Layout.fillWidth: true
                text: qsTr("%Ln day streak", "", card.p.streakDays || 0)
                font.family: Ui.displayFamily
                font.pixelSize: Ui.heading
                font.weight: Font.DemiBold
            }
            AppText {
                Layout.fillWidth: true
                text: card.lit ? qsTr("Done for today") : qsTr("%1 of %2 min today").arg(card.p.todayMinutes || 0).arg(card.p.streakGoal || 15)
                muted: true
                font.pixelSize: Ui.caption
            }
        }
        Row {
            spacing: Ui.px(1)
            Layout.alignment: Qt.AlignTop
            Repeater {
                model: card.p.mostFreezes || 2
                Icon { required property int index; glyph: G.freeze; size: Ui.base; color: index < (card.p.freezes || 0) ? "#6cc4ff" : Qt.alpha(roles.text, .15) }
            }
        }
    }
    ProgressWeek { Layout.fillWidth: true; cell: Ui.px(24) }
}
