import QtQuick

// The streak, small: a flame that lights once today's 15 minutes are in, the
// days in a row, and the freezes held. Clicked, it opens Progress.
Rectangle {
    id: chip
    property bool compact: false
    readonly property var p: backend.progress
    readonly property int days: p.streakDays || 0
    readonly property bool lit: !!p.litToday
    readonly property color flame: "#ff9632"
    signal clicked()
    implicitHeight: compact ? Ui.px(44) : Ui.px(52)
    radius: Ui.radius - 2
    color: lit ? Qt.tint(roles.surface, Qt.alpha(flame, area.containsMouse ? .2 : .14)) : area.containsMouse ? Ui.hover : Qt.alpha(roles.text, .04)
    border.color: lit ? Qt.alpha(flame, .35) : Ui.line
    Behavior on color { ColorAnimation { duration: Ui.calm } }
    Accessible.role: Accessible.Button
    Accessible.name: qsTr("Streak: %Ln days", "", days)

    Icon {
        id: fire
        anchors.left: parent.left
        anchors.leftMargin: chip.compact ? Math.round((parent.width - width) / 2) : Ui.px(12)
        anchors.verticalCenter: parent.verticalCenter
        glyph: G.fire
        size: Ui.px(chip.compact ? 20 : 24)
        color: chip.lit ? chip.flame : roles.textMuted
        // A small flicker while it burns.
        SequentialAnimation on scale {
            running: chip.lit && chip.visible
            loops: Animation.Infinite
            NumberAnimation { to: 1.08; duration: 900; easing.type: Easing.InOutSine }
            NumberAnimation { to: 1; duration: 900; easing.type: Easing.InOutSine }
        }
    }
    AppText {
        visible: chip.compact
        anchors.horizontalCenter: fire.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Ui.px(2)
        text: chip.days
        font.pixelSize: Ui.caption
        font.weight: Font.Bold
        color: chip.lit ? chip.flame : roles.textMuted
    }
    Column {
        visible: !chip.compact
        anchors.left: fire.right
        anchors.leftMargin: Ui.px(10)
        anchors.right: freezes.left
        anchors.verticalCenter: parent.verticalCenter
        spacing: 0
        AppText {
            width: parent.width
            text: qsTr("%Ln day streak", "", chip.days)
            font.weight: Font.Bold
            color: chip.lit ? roles.text : roles.text
        }
        AppText {
            width: parent.width
            text: chip.lit ? qsTr("Done for today") : qsTr("%1 of %2 min today").arg(chip.p.todayMinutes || 0).arg(chip.p.streakGoal || 15)
            muted: true
            font.pixelSize: Ui.caption
        }
    }
    Row {
        id: freezes
        visible: !chip.compact
        anchors.right: parent.right
        anchors.rightMargin: Ui.px(10)
        anchors.verticalCenter: parent.verticalCenter
        spacing: Ui.px(1)
        Repeater {
            model: chip.p.freezes || 0
            Icon { glyph: G.freeze; size: Ui.base; color: "#6cc4ff" }
        }
    }
    MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: chip.clicked() }
}
