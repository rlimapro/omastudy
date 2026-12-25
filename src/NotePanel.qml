import QtQuick
import QtQuick.Layouts

// Questions got wrong, a card or a summary: new or not.
Panel {
    id: panel
    property var app
    property string mode: "attach"  // "attach", "mistake", "card" or "summary"
    property int topic: 0
    property int mock: 0
    property var choices: []        // topics of a mock exam, to say whose question it is
    property int id: 0
    property string reason
    property int left: 0            // cards still to write, one per question wrong again
    readonly property var read: opened && mode === "attach" ? notebook.understood(main.text) : ({ count: 1 })
    readonly property int count: read.count
    readonly property bool question: mode === "attach" || mode === "mistake"
    title: left > 0 ? qsTr("Card %1 of %2").arg(made + 1).arg(made + left) : mode === "attach" ? qsTr("Attach questions you got wrong") : mode === "mistake" ? qsTr("Edit the question") : mode === "card" ? (id ? qsTr("Edit the card") : qsTr("New card")) : qsTr("Edit the summary")
    property int made: 0
    subtitle: left > 0 ? qsTr("Wrong again in the mistakes notebook: the point it asked, short. Skip what isn't worth a card.") : mode === "attach" ? qsTr("# before each statement, * before the right choice and, if you want, x before the one you marked.") : ""
    multiline: true
    firstFocus: main.area

    function clear() { for (const box of [main, back, reasoning]) box.text = ""; answer.text = ""; chosen.text = ""; link.text = ""; reason = "" }
    function attach(to, exam) {
        clear()
        mode = "attach"
        mock = exam
        choices = exam ? notebook.mockTopics(exam) : []
        topic = to || (choices.length ? choices[0].topic : 0)
        id = 0
        open()
    }
    function cards(to, count) {
        clear()
        mode = "card"
        id = 0
        topic = to
        made = 0
        left = count
        open()
    }
    function skip() {
        if (--left <= 0)
            return close()
        ++made
        clear()
        main.area.forceActiveFocus()
    }
    onClosed: left = 0
    function edit(row) {
        left = 0
        clear()
        mode = row.row
        id = row.id || 0
        topic = notebook.current.topic
        main.text = mode === "card" ? row.front || "" : mode === "mistake" ? row.question : row.text || ""
        back.text = row.back || ""
        answer.text = row.answer || ""
        chosen.text = row.chosen || ""
        reasoning.text = row.reasoning || ""
        link.text = row.reference || ""
        reason = row.reason || ""
        open()
    }
    onAccepted: {
        const more = { question: main.text, answer: answer.text, chosen: chosen.text, reasoning: reasoning.text, reason: reason, reference: link.text }
        const ok = mode === "attach" ? notebook.addMistakes(topic, main.text, more, mock) > 0
                 : mode === "mistake" ? notebook.editMistake(id, more)
                 : mode === "card" ? (id ? notebook.editCard(id, main.text, back.text) : notebook.addCard(topic, main.text, back.text) > 0)
                                   : notebook.saveSummary(topic, main.text)
        if (!ok)
            return
        if (left > 0)
            return skip()
        if (mock || mode === "card" && !id) {  // one after another
            clear()
            main.area.forceActiveFocus()
        } else {
            close()
        }
    }

    ColumnLayout {
        visible: panel.choices.length > 0 && panel.mode === "attach"
        Layout.fillWidth: true
        spacing: Ui.px(6)
        AppText { text: qsTr("Topic"); muted: true }
        Flow {
            Layout.fillWidth: true
            spacing: Ui.px(6)
            Repeater {
                model: panel.choices
                delegate: AppButton { required property var modelData; primary: modelData.topic === panel.topic; text: modelData.name; onClicked: panel.topic = modelData.topic }
            }
        }
    }
    TextBox {
        id: main
        objectName: "noteText"
        lines: panel.mode === "summary" ? 16 : panel.mode === "card" ? 3 : panel.mode === "attach" ? 12 : 8
        label: panel.mode === "card" ? qsTr("Question") : ""
        // Two questions, one of each kind, as they are expected.
        hint: panel.mode !== "attach" ? "" : ["# " + qsTr("Which of these uses the crase correctly?"), "A) " + qsTr("Voltei à casa cedo."), "* B) " + qsTr("Refiro-me à aluna nova."), "x C) " + qsTr("Começou à chover."), "",
                                             "# " + qsTr("In SQL, HAVING filters groups, not rows."), "* " + qsTr("Right"), "x " + qsTr("Wrong")].join("\n")
    }
    AppText { Layout.fillWidth: true; visible: panel.mode === "attach" && panel.count > 0 && text !== ""; text: panel.read.text || ""; color: panel.read.missing ? roles.warning : roles.textMuted; small: true; wrapMode: Text.Wrap }
    TextBox { id: back; visible: panel.mode === "card"; label: qsTr("Answer"); lines: 4 }
    TextBox { id: reasoning; visible: panel.question && panel.count < 2; label: qsTr("Your reasoning at the time, if you want"); lines: 3 }
    FormRow {
        visible: panel.mode === "mistake"  // when attaching, the marks say it
        label: qsTr("Answers")
        AppField { id: answer; implicitWidth: Ui.px(110); placeholderText: qsTr("the right one") }
        AppField { id: chosen; implicitWidth: Ui.px(110); placeholderText: qsTr("yours") }
    }
    FormRow {
        visible: panel.question && panel.count < 2
        label: qsTr("Why")
        Choice {
            Layout.fillWidth: true
            label: qsTr("Why")
            options: [{ value: "unknown", text: qsTr("Didn't know") }, { value: "confused", text: qsTr("Mixed up") }, { value: "misread", text: qsTr("Misread") }, { value: "careless", text: qsTr("Careless") }]
            value: panel.reason || undefined
            onPicked: v => panel.reason = panel.reason === v ? "" : v
        }
    }
    FormRow { visible: panel.mode === "mistake"; label: qsTr("Link"); AppField { id: link; Layout.fillWidth: true; placeholderText: qsTr("may be left blank") } }
    buttons: [AppButton { primary: true; text: qsTr("Save"); key: "Ctrl+Enter"; onClicked: panel.accepted() },
              AppButton { visible: panel.left > 0; quiet: true; text: qsTr("Skip"); onClicked: panel.skip() }]
}
