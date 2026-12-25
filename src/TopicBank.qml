import QtQuick
import QtQuick.Layouts

// The topic's question notebooks on another site (TecConcursos): links to
// open them, how far through the main one is, how many wrong ones wait, and
// the word left for next time. All optional; the plan never depends on it.
Card {
    id: card
    property int topic: 0
    property var bank: ({})
    function refresh() { bank = topic ? backend.topicBank(topic) : ({}) }
    onTopicChanged: { refresh(); load() }
    Connections { target: backend; function onChanged() { card.refresh() } }
    function load() { link.text = bank.link || ""; errorsLink.text = bank.errorsLink || ""; total.text = bank.total || "" }
    function store() {
        if (link.text.trim() === (bank.link || "") && errorsLink.text.trim() === (bank.errorsLink || "") && (Number(total.text) || 0) === (bank.total || 0))
            return
        backend.setTopicBank(topic, link.text, errorsLink.text, Number(total.text) || 0)
    }
    spacing: Ui.px(12)

    RowLayout {
        Layout.fillWidth: true
        spacing: Ui.px(8)
        AppText { text: qsTr("Question notebooks"); font.family: Ui.displayFamily; font.weight: Font.DemiBold }
        HelpTip { title: qsTr("Question notebooks"); body: qsTr("Links to this topic's notebook and mistakes notebook on your question site, to open them from the focus. The number of questions is only for the progress: change it when the notebook's filters change.") }
        Item { Layout.fillWidth: true }
        AppText { visible: text !== ""; text: card.bank.progress || ""; muted: true; small: true }
    }
    Rectangle {
        visible: (card.bank.total || 0) > 0
        Layout.fillWidth: true
        implicitHeight: Ui.px(6)
        radius: height / 2
        color: Qt.alpha(roles.text, .08)
        Rectangle {
            width: parent.width * Math.min(1, (card.bank.done || 0) / Math.max(1, card.bank.total || 1))
            height: parent.height
            radius: height / 2
            color: roles.kindQuestions
        }
    }
    GridLayout {
        Layout.fillWidth: true
        columns: 3
        columnSpacing: Ui.px(10)
        rowSpacing: Ui.px(8)
        AppText { text: qsTr("Notebook"); muted: true; small: true }
        AppField { id: link; objectName: "bankLink"; Layout.fillWidth: true; placeholderText: qsTr("Link to the notebook"); onEditingFinished: card.store() }
        AppButton { quiet: true; glyph: G.open; text: qsTr("Open"); enabled: (card.bank.link || "") !== ""; onClicked: Qt.openUrlExternally(card.bank.link) }
        AppText { text: qsTr("Mistakes"); muted: true; small: true }
        AppField { id: errorsLink; objectName: "bankErrorsLink"; Layout.fillWidth: true; placeholderText: qsTr("Link to the mistakes notebook"); onEditingFinished: card.store() }
        AppButton { quiet: true; glyph: G.open; text: (card.bank.errors || 0) > 0 ? qsTr("Open (%1)").arg(card.bank.errors) : qsTr("Open"); enabled: (card.bank.errorsLink || "") !== ""; onClicked: Qt.openUrlExternally(card.bank.errorsLink) }
        AppText { text: qsTr("Questions"); muted: true; small: true }
        RowLayout {
            Layout.columnSpan: 2
            spacing: Ui.px(10)
            AppField { id: total; objectName: "bankTotal"; implicitWidth: Ui.px(90); placeholderText: qsTr("how many"); onEditingFinished: card.store(); validator: IntValidator { bottom: 0; top: 99999 } }
            AppText { visible: text !== ""; text: (card.bank.totalOn || "") !== "" ? qsTr("as of %1").arg(card.bank.totalOn) : ""; muted: true; small: true }
            AppText { visible: card.bank.over || false; text: qsTr("more done than it has: check the number"); color: roles.danger; small: true }
        }
    }
    AppText {
        visible: (card.bank.note || "") !== ""
        Layout.fillWidth: true
        text: qsTr("Note of %1: %2").arg(card.bank.noteOn || "").arg(card.bank.note || "")
        muted: true
        small: true
        wrapMode: Text.Wrap
    }
}
