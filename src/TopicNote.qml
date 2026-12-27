import QtQuick
import QtQuick.Layouts

// What to do the next time the topic comes: a word kept with it, edited here,
// and theory asked for again once the topic has moved past it.
Card {
    id: card
    property int topic: 0
    property var bank: ({})
    property int asking: 0          // focuses picked, before confirming
    readonly property int askedFocuses: Math.round((bank.asked || 0) / Math.max(1, backend.settings.focus))
    function refresh() { bank = topic ? backend.topicBank(topic) : ({}); if (!note.activeFocus) note.text = bank.note || "" }
    onTopicChanged: { asking = 0; refresh() }
    Connections { target: backend; function onChanged() { card.refresh() } }
    function store() {
        if (note.text.trim() !== (bank.note || ""))
            backend.setTopicNote(topic, note.text)
    }
    accented: (bank.asked || 0) > 0
    spacing: Ui.px(12)

    RowLayout {
        Layout.fillWidth: true
        spacing: Ui.px(8)
        AppText { text: qsTr("Next time"); font.family: Ui.displayFamily; font.weight: Font.DemiBold }
        HelpTip {
            title: qsTr("Next time")
            body: qsTr("A word for when this topic comes back: what to look at, what was left half seen. It shows in the focus the next time the topic comes on another day, or in the theory you ask for, and stays until you change it.")
        }
        Item { Layout.fillWidth: true }
        // Theory asked for and not done yet.
        Rectangle {
            visible: (card.bank.asked || 0) > 0
            implicitHeight: Ui.px(26)
            implicitWidth: askedRow.implicitWidth + Ui.px(20)
            radius: height / 2
            color: Qt.alpha(roles.kindTheory, .14)
            border.width: 1
            border.color: Qt.alpha(roles.kindTheory, .35)
            RowLayout {
                id: askedRow
                anchors.centerIn: parent
                spacing: Ui.px(6)
                Icon { glyph: G.school; color: roles.kindTheory; size: Ui.base }
                AppText { text: qsTr("Theory asked · %Ln focuses", "", Math.max(1, card.askedFocuses)); color: roles.kindTheory; small: true; font.weight: Font.DemiBold }
            }
        }
        AppButton { visible: (card.bank.asked || 0) > 0; bare: true; text: qsTr("Call off"); onClicked: backend.askTheory(card.topic, 0, "") }
    }

    AppField {
        id: note
        objectName: "topicNote"
        Layout.fillWidth: true
        placeholderText: qsTr("E.g. words with two spellings, plural of compound nouns")
        maximumLength: 300
        onEditingFinished: card.store()
    }
    AppText {
        visible: (card.bank.noteOn || "") !== "" && note.text.trim() === (card.bank.note || "")
        text: qsTr("Written on %1").arg(card.bank.noteOn || "")
        muted: true
        small: true
    }

    // Theory again, a few focuses, once the topic has moved on to questions
    // or reviews: the questions often show what needs a proper look.
    RowLayout {
        visible: (card.bank.canAsk || false) && (card.bank.asked || 0) === 0
        Layout.fillWidth: true
        Layout.topMargin: Ui.px(2)
        spacing: Ui.px(8)
        Icon { glyph: G.school; color: roles.kindTheory; size: Ui.base + 1 }
        AppText { text: qsTr("Ask for theory"); font.weight: Font.DemiBold }
        HelpTip {
            title: qsTr("Ask for theory")
            body: qsTr("The theory is over, but the questions showed something worth studying properly. Pick how many focuses: they come the next time the subject has its turn, with the note above. The reviews wait until then and go on where they were.")
        }
        Item { Layout.fillWidth: true }
        // How many focuses: a small segmented control.
        Rectangle {
            implicitHeight: Ui.px(32)
            implicitWidth: segments.implicitWidth + Ui.px(6)
            radius: Ui.corner
            color: Qt.alpha(roles.text, .05)
            border.width: 1
            border.color: Ui.line
            Row {
                id: segments
                anchors.centerIn: parent
                spacing: Ui.px(2)
                Repeater {
                    model: [1, 2, 3]
                    delegate: Rectangle {
                        id: segment
                        required property int modelData
                        readonly property bool chosen: card.asking === modelData
                        width: label.implicitWidth + Ui.px(22)
                        height: Ui.px(26)
                        radius: Ui.corner - 2
                        color: chosen ? roles.kindTheory : hit.containsMouse ? Ui.hover : "transparent"
                        Behavior on color { ColorAnimation { duration: Ui.fast } }
                        AppText {
                            id: label
                            anchors.centerIn: parent
                            text: qsTr("%Ln focuses", "", segment.modelData)
                            small: true
                            font.weight: Font.DemiBold
                            color: segment.chosen ? roles.onAccent : roles.text
                        }
                        MouseArea {
                            id: hit
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: card.asking = segment.chosen ? 0 : segment.modelData
                        }
                        Accessible.role: Accessible.Button
                        Accessible.name: label.text
                    }
                }
            }
        }
    }
    RowLayout {
        visible: card.asking > 0 && (card.bank.asked || 0) === 0
        Layout.fillWidth: true
        spacing: Ui.px(10)
        AppText {
            Layout.fillWidth: true
            text: note.text.trim() === "" ? qsTr("Write above what you want to see, so the focus knows.") : qsTr("%Ln focuses of theory on “%1”.", "", card.asking).arg(note.text.trim())
            muted: true
            small: true
            wrapMode: Text.Wrap
        }
        AppButton {
            objectName: "askTheory"
            primary: true
            glyph: G.check
            text: qsTr("Ask")
            onClicked: { card.store(); backend.askTheory(card.topic, card.asking, note.text); card.asking = 0 }
        }
    }
}
