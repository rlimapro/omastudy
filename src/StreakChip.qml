import QtQuick
import QtQuick.Templates as T

// The streak, small: a flame with the days in a row and the last seven days
// as dots. Hovered or clicked, a card beside it tells the rest.
Rectangle {
    id: chip
    property bool compact: false
    readonly property var p: backend.progress
    readonly property int days: p.streakDays || 0
    readonly property bool lit: !!p.litToday
    readonly property color flame: "#ff9632"
    readonly property color ice: "#6cc4ff"
    readonly property int goal: p.streakGoal || 15
    property bool pinned: false
    signal clicked()
    implicitHeight: Ui.px(44)
    radius: Ui.radius - 2
    color: area.containsMouse || card.visible ? Ui.hover : "transparent"
    border.color: card.visible ? Ui.lineStrong : Ui.line
    Behavior on color { ColorAnimation { duration: Ui.fast } }
    Accessible.role: Accessible.Button
    Accessible.name: qsTr("Streak: %Ln days", "", days)

    function ink(status) {
        return status === "studied" ? flame : status === "frozen" ? ice : status === "missed" ? roles.danger : Qt.alpha(roles.text, .18)
    }

    Row {
        id: head
        anchors.left: parent.left
        anchors.leftMargin: chip.compact ? Math.round((parent.width - width) / 2) : Ui.px(10)
        anchors.verticalCenter: parent.verticalCenter
        spacing: Ui.px(5)
        Icon {
            id: fire
            anchors.verticalCenter: parent.verticalCenter
            glyph: G.fire
            size: Ui.px(20)
            color: chip.lit ? chip.flame : roles.textMuted
            SequentialAnimation on scale {
                running: chip.lit && chip.visible
                loops: Animation.Infinite
                NumberAnimation { to: 1.08; duration: 900; easing.type: Easing.InOutSine }
                NumberAnimation { to: 1; duration: 900; easing.type: Easing.InOutSine }
            }
        }
        AppText {
            anchors.verticalCenter: parent.verticalCenter
            text: chip.days
            font.weight: Font.Bold
            font.pixelSize: chip.compact ? Ui.caption : Ui.base + 1
            color: chip.lit ? chip.flame : roles.text
        }
    }
    // The week as dots, the last one today.
    Row {
        visible: !chip.compact
        anchors.right: parent.right
        anchors.rightMargin: Ui.px(12)
        anchors.verticalCenter: parent.verticalCenter
        spacing: Ui.px(5)
        Repeater {
            model: chip.p.week || []
            delegate: Rectangle {
                required property var modelData
                readonly property bool marked: modelData.status === "studied" || modelData.status === "frozen" || modelData.status === "missed"
                anchors.verticalCenter: parent.verticalCenter
                width: Ui.px(modelData.today ? 10 : 8)
                height: width
                radius: width / 2
                color: marked ? chip.ink(modelData.status) : "transparent"
                border.width: marked ? 0 : 1.5
                border.color: modelData.today ? Qt.alpha(roles.text, .55) : Qt.alpha(roles.text, .22)
            }
        }
    }

    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: chip.pinned = !chip.pinned
    }
    Timer { id: linger; interval: 180; onTriggered: if (!chip.pinned && !area.containsMouse && !cardHover.hovered) card.close() }
    Connections {
        target: area
        function onContainsMouseChanged() { if (area.containsMouse) card.open(); else linger.restart() }
    }
    onPinnedChanged: pinned ? card.open() : linger.restart()

    T.Popup {
        id: card
        x: chip.width + Ui.px(10)
        y: chip.height - height
        width: Ui.px(300)
        implicitHeight: contentItem.implicitHeight + topPadding + bottomPadding
        padding: Ui.px(18)
        closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutsideParent
        onClosed: chip.pinned = false
        enter: Transition {
            NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Ui.fast; easing.type: Easing.OutCubic }
            NumberAnimation { property: "x"; from: chip.width; to: chip.width + Ui.px(10); duration: Ui.fast; easing.type: Easing.OutCubic }
        }
        background: Rectangle {
            color: Qt.tint(roles.background, Qt.alpha(roles.text, .06))
            border.color: Ui.lineStrong
            radius: Ui.radius
        }
        contentItem: Column {
            spacing: Ui.px(14)
            Row {
                spacing: Ui.px(10)
                Icon { anchors.verticalCenter: parent.verticalCenter; glyph: G.fire; size: Ui.px(28); color: chip.lit ? chip.flame : roles.textMuted }
                Column {
                    anchors.verticalCenter: parent.verticalCenter
                    AppText { text: qsTr("%Ln day streak", "", chip.days); font.weight: Font.Bold; font.pixelSize: Ui.base + 2 }
                    AppText { text: qsTr("Best: %Ln days", "", chip.p.bestDays || 0); muted: true; small: true }
                }
            }
            ProgressWeek { width: parent.width; cell: Ui.px(26) }
            Meter {
                width: parent.width
                name: chip.lit ? qsTr("Done for today") : qsTr("Today")
                detail: qsTr("%1 of %2 min").arg(chip.p.todayMinutes || 0).arg(chip.goal)
                share: Math.min(1, (chip.p.todayMinutes || 0) / chip.goal)
                ink: chip.flame
            }
            Row {
                spacing: Ui.px(8)
                Icon { anchors.verticalCenter: parent.verticalCenter; glyph: G.freeze; size: Ui.base; color: chip.ice }
                AppText { anchors.verticalCenter: parent.verticalCenter; text: qsTr("%1 of %2 freezes").arg(chip.p.freezes || 0).arg(chip.p.mostFreezes || 2); small: true }
            }
            AppButton {
                quiet: true
                glyph: G.progress
                text: qsTr("See progress")
                onClicked: { card.close(); chip.clicked() }
            }
        }
        // The card stays while the pointer is on it.
        HoverHandler { id: cardHover; onHoveredChanged: if (!hovered && !chip.pinned) linger.restart() }
    }
}
