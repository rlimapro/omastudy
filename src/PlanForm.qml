import QtQuick
import QtQuick.Layouts

// Name, kind of questions and dates: for a new plan and for the one at hand.
ColumnLayout {
    id: form
    property string planName
    property var kind: undefined        // "judge" or "choice"; undefined until chosen
    property int options: 5
    property string start               // ISO
    property string exam
    property bool noticeOut: false
    property bool noticeChosen: false
    property bool fresh: true           // not the plan at hand
    property bool asked: false          // shows what is missing
    property bool full: true
    readonly property Item first: name
    readonly property bool optionsOk: kind !== "choice" || Number(count.text) >= 3 && Number(count.text) <= 10
    readonly property bool valid: name.text.trim() !== "" && kind !== undefined && optionsOk && startField.ok && examField.ok && foreseen.valid
    readonly property var foreseen: backend.foresee(startField.iso || start, examField.iso, fresh)
    readonly property var values: ({ name: name.text, options: kind === "judge" ? 2 : Number(count.text) || 0, start: startField.iso, exam: examField.iso, notice: noticeOut })
    spacing: Ui.px(14)

    function load(plan) {
        name.text = plan.name || ""
        kind = plan.options === undefined ? undefined : plan.options === 2 ? "judge" : "choice"
        count.text = plan.options > 2 ? plan.options : 5
        startField.text = backend.dateText(plan.start || backend.today.date || "")
        examField.text = backend.dateText(plan.exam || "")
        noticeOut = plan.notice || false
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

    FormRow {
        label: qsTr("Plan")
        AppField { id: name; objectName: "planName"; Layout.fillWidth: true; placeholderText: qsTr("Exam and position"); wrong: form.asked && text.trim() === "" }
    }
    FormRow {
        label: qsTr("Questions")
        Choice {
            objectName: "planKind"
            Layout.fillWidth: true
            label: qsTr("Questions")
            options: [{ value: "judge", text: qsTr("True or false") }, { value: "choice", text: qsTr("Multiple choice") }]
            value: form.kind
            onPicked: v => form.kind = v
        }
    }
    AppText { visible: form.asked && form.kind === undefined; text: qsTr("Choose the kind of questions: it changes how your score is read."); color: roles.danger; small: true; Layout.fillWidth: true; wrapMode: Text.Wrap }
    FormRow {
        visible: form.kind === "choice"
        label: qsTr("Choices")
        AppField { id: count; implicitWidth: Ui.px(60); text: "5"; inputMethodHints: Qt.ImhDigitsOnly; validator: IntValidator { bottom: 1; top: 10 } wrong: !form.optionsOk }
        AppText { text: qsTr("in each question"); muted: true }
    }
    FormRow {
        label: qsTr("Notice")
        Choice {
            Layout.fillWidth: true
            label: qsTr("Notice")
            options: [{ value: false, text: qsTr("Not out yet") }, { value: true, text: qsTr("Already out") }]
            value: form.noticeOut
            onPicked: v => { form.noticeOut = v; form.noticeChosen = true }
        }
    }
    FormRow {
        label: qsTr("Starts on")
        DateField { id: startField }
    }
    FormRow {
        label: qsTr("Exam")
        DateField { id: examField; objectName: "examField"; optional: true; onIsoChanged: if (iso && !form.noticeChosen) form.noticeOut = true }
        AppText { text: qsTr("may be left blank"); muted: true; small: true; Layout.fillWidth: true }
    }
    AppText {
        visible: startField.ok && examField.ok && text !== ""
        Layout.fillWidth: true
        text: form.foreseen.text || ""
        color: form.foreseen.valid ? roles.textMuted : roles.danger
        wrapMode: Text.Wrap
    }
}
