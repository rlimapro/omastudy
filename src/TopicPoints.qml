import QtQuick
import QtQuick.Layouts

// A topic's points seen: when each came in, how often and when it was last
// seen. Added here or in the log; renamed with a double click.
Card {
    id: card
    property int topic: 0
    property var points: []
    property int editing: 0
    function refresh() { points = topic ? backend.pointsOf(topic) : [] }
    onTopicChanged: refresh()
    Connections { target: backend; function onChanged() { card.refresh() } }
    padding: Ui.px(20)
    spacing: Ui.px(12)

    RowLayout {
        Layout.fillWidth: true
        spacing: Ui.px(6)
        AppText { text: qsTr("Points seen"); font.weight: Font.DemiBold }
        AppText { visible: card.points.length > 0; text: card.points.length; muted: true; small: true }
        HelpTip { title: qsTr("Points seen"); body: qsTr("The parts of this topic you went through, and when. Optional: add them here or when you log a focus. Double-click one to rename it; the same name twice makes them one.") }
        Item { Layout.fillWidth: true }
    }
    Flow {
        Layout.fillWidth: true
        spacing: Ui.px(8)
        Repeater {
            model: card.points
            delegate: Rectangle {
                id: chip
                required property var modelData
                readonly property bool editing: card.editing === modelData.point
                width: editing ? Ui.px(220) : chipRow.implicitWidth + Ui.px(24)
                height: Ui.px(44)
                radius: Ui.radius - 2
                color: chipHover.hovered || editing ? Ui.hover : Ui.sunken
                border.width: 1
                border.color: editing ? roles.accent : Ui.line
                Behavior on color { ColorAnimation { duration: Ui.fast } }
                HoverHandler { id: chipHover }
                TapHandler { onDoubleTapped: { card.editing = chip.modelData.point; rename.text = chip.modelData.name; rename.selectAll(); rename.forceActiveFocus() } }
                Row {
                    id: chipRow
                    visible: !chip.editing
                    anchors.left: parent.left
                    anchors.leftMargin: Ui.px(12)
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Ui.px(10)
                    Column {
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: Ui.px(1)
                        AppText { text: chip.modelData.name; small: true; font.weight: Font.DemiBold }
                        AppText {
                            text: chip.modelData.seen > 0 ? qsTr("since %1 · seen %Ln× · last %2", "", chip.modelData.seen).arg(chip.modelData.created).arg(chip.modelData.last)
                                                          : qsTr("since %1 · not logged yet").arg(chip.modelData.created)
                            font.pixelSize: Ui.caption
                            muted: true
                        }
                    }
                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        width: Ui.px(20)
                        height: width
                        radius: width / 2
                        opacity: chipHover.hovered ? 1 : 0
                        color: dropHover.hovered ? Qt.alpha(roles.warning, .2) : "transparent"
                        Icon { anchors.centerIn: parent; glyph: G.close; size: Ui.caption; color: dropHover.hovered ? roles.warning : roles.textMuted }
                        HoverHandler { id: dropHover; cursorShape: Qt.PointingHandCursor }
                        TapHandler { onTapped: backend.removePoint(chip.modelData.point) }
                        Accessible.role: Accessible.Button
                        Accessible.name: qsTr("Remove %1").arg(chip.modelData.name)
                    }
                }
                TextInput {
                    id: rename
                    visible: chip.editing
                    anchors.fill: parent
                    anchors.leftMargin: Ui.px(12)
                    anchors.rightMargin: Ui.px(12)
                    verticalAlignment: TextInput.AlignVCenter
                    color: roles.text
                    font.family: Ui.family
                    font.pixelSize: Ui.small
                    maximumLength: 80
                    selectionColor: Qt.alpha(roles.accent, .35)
                    onAccepted: { backend.renamePoint(chip.modelData.point, text); card.editing = 0 }
                    Keys.onEscapePressed: card.editing = 0
                    onActiveFocusChanged: if (!activeFocus && chip.editing) card.editing = 0
                }
            }
        }
        // A new point.
        Rectangle {
            width: Math.max(Ui.px(170), entry.implicitWidth + Ui.px(44))
            height: Ui.px(44)
            radius: Ui.radius - 2
            color: "transparent"
            border.width: 1
            border.color: entry.activeFocus ? roles.accent : Qt.alpha(roles.text, .22)
            Icon { id: plus; anchors.left: parent.left; anchors.leftMargin: Ui.px(12); anchors.verticalCenter: parent.verticalCenter; glyph: G.plus; size: Ui.small; color: entry.activeFocus ? roles.accent : roles.textMuted }
            TextInput {
                id: entry
                objectName: "topicPointEntry"
                anchors.left: plus.right
                anchors.leftMargin: Ui.px(8)
                anchors.right: parent.right
                anchors.rightMargin: Ui.px(12)
                anchors.verticalCenter: parent.verticalCenter
                clip: true
                color: roles.text
                font.family: Ui.family
                font.pixelSize: Ui.small
                maximumLength: 80
                selectionColor: Qt.alpha(roles.accent, .35)
                Accessible.name: qsTr("Add a point")
                onAccepted: { if (backend.addPoint(card.topic, text)) text = "" }
                Keys.onEscapePressed: focus = false
                AppText { visible: !entry.text; anchors.verticalCenter: parent.verticalCenter; text: qsTr("Add a point"); small: true; muted: true }
            }
        }
    }
}
