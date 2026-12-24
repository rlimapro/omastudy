import QtQuick
import QtQuick.Layouts

// Name, board and dates: for a new plan and for the one at hand.
ColumnLayout {
    id: form
    property string planName
    property string board               // the exam board, or "" when not known
    property int options: 5             // the plan's own, kept unless the board says otherwise
    property string start               // ISO
    property string exam
    property bool noticeOut: false
    property bool noticeChosen: false
    property bool fresh: true           // not the plan at hand
    property bool asked: false          // shows what is missing
    property bool full: true
    readonly property Item first: name
    // Cebraspe asks right or wrong; the others, one of five.
    readonly property var boards: ["Cebraspe", "FGV", "FCC", "Vunesp", "Cesgranrio", "IBFC", "Quadrix", "Instituto AOCP", "Idecan", "Consulplan", "IADES", "Fundatec"]
    readonly property int optionsByBoard: board === "" ? options : board === "Cebraspe" ? 2 : options === 2 ? 5 : options
    // Before the notice there is no exam date: the plan studies by the last
    // notice, in a cycle, and the date comes with the new one.
    readonly property string examIso: noticeOut ? examField.iso : ""
    readonly property bool examOk: !noticeOut || examField.ok
    readonly property bool valid: name.text.trim() !== "" && startField.ok && examOk && foreseen.valid
    readonly property var foreseen: backend.foresee(startField.iso || start, examIso, fresh)
    readonly property var values: ({ name: name.text, options: optionsByBoard, start: startField.iso, exam: examIso, notice: noticeOut, board: board })
    function noticeIsOut() {
        noticeOut = true
        noticeChosen = true
        examField.forceActiveFocus()
    }
    spacing: Ui.px(16)

    function load(plan) {
        name.text = plan.name || ""
        options = plan.options > 1 ? plan.options : 5
        board = plan.board || (plan.options === 2 ? "Cebraspe" : "")
        if (board !== "" && !boards.includes(board)) {
            const known = boards.find(b => b.toLowerCase().includes(board.toLowerCase()) || board.toLowerCase().includes(b.toLowerCase()))
            board = known || board
        }
        startField.text = backend.dateText(plan.start || backend.today.date || "")
        examField.text = backend.dateText(plan.exam || "")
        noticeOut = plan.notice || !!plan.exam
        noticeChosen = plan.notice !== undefined
        fresh = plan.id === undefined
        asked = false
    }

    component DateField: AppField {
        property bool optional: false
        readonly property string iso: backend.parseDate(text)
        readonly property bool ok: iso !== "" || optional && text.trim() === ""
        implicitWidth: Ui.px(130)
        placeholderText: backend.dateHint()
        wrong: !ok && (form.asked || !activeFocus && text !== "")
    }
    component Label: RowLayout {
        property alias text: words.text
        property alias help: tip.body
        spacing: Ui.px(6)
        AppText { id: words; font.weight: Font.Medium; small: true }
        HelpTip { id: tip; visible: body !== ""; title: words.text }
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: Ui.px(6)
        Label { text: qsTr("Plan") }
        AppField { id: name; objectName: "planName"; Layout.fillWidth: true; placeholderText: qsTr("Exam and position"); wrong: form.asked && text.trim() === "" }
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: Ui.px(14)
        ColumnLayout {
            Layout.fillWidth: true
            spacing: Ui.px(6)
            Label { text: qsTr("Board"); help: qsTr("Optional. The board that runs the exam, or the one expected before the notice. Cebraspe's questions are right or wrong, and a wrong one takes a right one away: the estimated score counts that.") }
            Select {
                objectName: "planBoard"
                Layout.fillWidth: true
                placeholder: qsTr("Not known yet")
                options: [{ value: "", text: qsTr("Not known yet") }].concat(form.boards.map(b => ({ value: b, text: b })))
                value: form.board
                onPicked: v => form.board = v
            }
        }
        ColumnLayout {
            spacing: Ui.px(6)
            Label { text: qsTr("Study starts"); help: qsTr("The first day of the study cycle, with tasks.") }
            RowLayout {
                spacing: Ui.px(6)
                DateField { id: startField; objectName: "startField" }
                DatePicker { iso: startField.iso; onPicked: day => startField.text = backend.dateText(day) }
            }
        }
    }
    ColumnLayout {
        Layout.fillWidth: true
        spacing: Ui.px(6)
        Label {
            text: qsTr("Notice")
            help: form.noticeOut ? qsTr("Mock exams every week. With the exam date, the last weeks turn to reviews and questions.")
                                 : qsTr("The plan starts as pre-notice: mock exams every two weeks and no exam date. When the notice comes out, import it over this plan, or change it here.")
        }
        Choice {
            objectName: "noticeOut"
            Layout.fillWidth: true
            label: qsTr("Notice")
            options: [{ value: false, text: qsTr("Not out yet") }, { value: true, text: qsTr("Out, for my exam") }]
            value: form.noticeOut
            onPicked: v => { form.noticeOut = v; form.noticeChosen = true }
        }
    }
    ColumnLayout {
        visible: form.noticeOut
        spacing: Ui.px(6)
        Label { text: qsTr("Exam"); help: qsTr("If the notice gives it. Without it the plan keeps its cycle.") }
        RowLayout {
            spacing: Ui.px(6)
            DateField { id: examField; objectName: "examField"; optional: true }
            DatePicker { iso: examField.iso; least: startField.iso; onPicked: day => examField.text = backend.dateText(day) }
        }
    }
    RowLayout {
        visible: startField.ok && form.examOk && (form.foreseen.text || "") !== ""
        Layout.fillWidth: true
        spacing: Ui.px(8)
        Icon { Layout.alignment: Qt.AlignTop; glyph: form.foreseen.valid ? G.info : G.alert; size: Ui.base; color: form.foreseen.valid ? roles.textMuted : roles.danger }
        AppText { Layout.fillWidth: true; text: form.foreseen.text || ""; color: form.foreseen.valid ? roles.textMuted : roles.danger; small: true; wrapMode: Text.Wrap }
    }
}
