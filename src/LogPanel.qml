import QtQuick
import QtQuick.Layouts

Panel {
    id: panel
    property var app
    property var form: ({})
    property var kind: form.kind
    property bool fromSession: false
    property bool wasRunning: false
    property bool askQuestions: false
    property var rating: 0            // 0: not chosen
    property bool touched: false
    property bool missing: false
    property bool saved: false
    readonly property bool editing: (form.session || 0) > 0
    readonly property bool own: (form.task || 0) === 0 && !editing
    readonly property int right: Number(correct.text) || 0
    readonly property int wrongs: Number(wrong.text) || 0
    readonly property int blanks: Number(blank.text) || 0
    readonly property int total: right + wrongs + blanks
    readonly property int spent: Ui.minutes(time.text)
    readonly property string date: own ? day.iso : form.date || ""
    readonly property var need: {
        if (!opened)
            return { needed: false, suggested: 0 }
        return backend.ratingFor(result(0))
    }
    onNeedChanged: if (!touched) rating = need.suggested || 0

    title: form.title || ""
    subtitle: form.subject || ""
    firstFocus: kind === "questions" ? correct : kind === "review" ? recall : saveButton

    function result(chosen) {
        return Object.assign({}, form, { kind: kind, minutes: spent, correct: right, wrong: wrongs, blank: blanks, rating: chosen, theoryDone: finished.checked, date: date, points: seen.visible ? seen.chosen : (form.points || []) })
    }
    function openFor(values, session) {
        if (!values || !values.kind || (!values.topic && values.kind !== "mock_fix" && values.kind !== "practice"))
            return
        form = values
        kind = values.kind
        touched = false
        missing = false
        saved = false
        fromSession = session || false
        backend.setLogging(true)
        // The clock waits while the form is open; a break goes on.
        wasRunning = fromSession && backend.timer.running && backend.timer.phase === "focus"
        if (wasRunning)
            backend.timer.pause()
        correct.text = values.correct || ""
        wrong.text = values.wrong || ""
        blank.text = values.blank || ""
        time.text = values.minutes || ""
        seen.load(values.topic || 0, values.points || [])
        day.text = backend.dateText(values.date)
        finished.checked = values.theoryDone || false
        askQuestions = (values.correct || 0) + (values.wrong || 0) + (values.blank || 0) > 0
        rating = values.rating || 0
        touched = rating > 0
        open()
    }
    // The questions got wrong may go to the notebook.
    property bool attach: false
    second: wrongs > 0 && (form.topic || 0) > 0
    onAcceptedSecond: { attach = true; accepted(); attach = false }
    onAccepted: {
        if (own && (day.iso === "" || day.iso > backend.today.date)) {
            day.forceActiveFocus()
            return
        }
        if (spent < 1 || spent > 960) {
            time.forceActiveFocus()
            return
        }
        if (need.needed && !rating) {
            missing = true
            recall.forceActiveFocus()
            return
        }
        if (backend.save(result(rating))) {
            saved = true
            const topic = attach ? form.topic : 0
            close()
            app.logged()
            if (topic)
                app.attach(topic, 0)
        }
    }
    onClosed: {
        if (wasRunning && !saved)
            backend.timer.resume()
        backend.setLogging(false)
    }

    FormRow {
        visible: panel.own
        label: qsTr("Kind")
        Choice {
            Layout.fillWidth: true
            label: qsTr("Kind")
            options: [{ value: "theory", text: qsTr("Theory") }, { value: "questions", text: qsTr("Questions") }, { value: "review", text: qsTr("Review") }]
            value: panel.kind
            onPicked: v => panel.kind = v
        }
    }
    FormRow {
        visible: panel.own
        label: qsTr("Day")
        AppField { id: day; readonly property string iso: backend.parseDate(text); implicitWidth: Ui.px(120); placeholderText: backend.dateHint(); wrong: iso === "" || iso > backend.today.date }
    }

    PointsField {
        id: seen
        visible: (panel.form.topic || 0) > 0 && ["theory", "questions", "review", "lesson"].includes(panel.kind)
        Layout.fillWidth: true
    }
    AppCheck {
        id: finished
        visible: panel.kind === "lesson" || panel.kind === "theory" && !panel.form.reinforce
        text: panel.kind === "lesson" ? (checked ? qsTr("Lesson finished: the next one comes next time") : qsTr("Lesson finished. Unchecked, it goes on next time.")) : checked ? qsTr("Theory finished: questions come next") : qsTr("Theory finished. Unchecked, the topic goes on next time.")
        Layout.fillWidth: true
    }
    AppText {
        visible: panel.kind === "theory" && (panel.form.reinforce || 0) > 0
        Layout.fillWidth: true
        text: qsTr("%Ln min of going over the theory left, this session included.", "", panel.form.reinforce || 0)
        muted: true
        wrapMode: Text.Wrap
    }

    AppButton {
        visible: panel.kind === "theory" && !panel.askQuestions
        bare: true
        text: qsTr("Did some questions too?")
        onClicked: { panel.askQuestions = true; correct.forceActiveFocus() }
    }
    FormRow {
        visible: panel.kind === "questions" || panel.kind === "review" || panel.kind === "theory" && panel.askQuestions
        label: panel.kind === "questions" ? qsTr("Questions") : qsTr("Questions, if any")
        AppField { id: correct; objectName: "correct"; implicitWidth: Ui.px(74); placeholderText: qsTr("right"); validator: IntValidator { bottom: 0; top: 999 } }
        AppField { id: wrong; objectName: "wrong"; implicitWidth: Ui.px(74); placeholderText: qsTr("wrong"); validator: IntValidator { bottom: 0; top: 999 } }
        AppField { id: blank; objectName: "blank"; implicitWidth: Ui.px(74); placeholderText: qsTr("blank"); validator: IntValidator { bottom: 0; top: 999 } }
        AppText { visible: panel.total > 0; text: qsTr("%1 of %2").arg(panel.right).arg(panel.total); muted: true }
    }
    FormRow {
        visible: panel.need.needed
        label: qsTr("Recall")
        Choice {
            id: recall
            objectName: "recall"
            Layout.fillWidth: true
            numbered: true
            label: qsTr("Recall")
            options: [{ value: 1, text: qsTr("Forgot") }, { value: 2, text: qsTr("Hard") }, { value: 3, text: qsTr("Good") }, { value: 4, text: qsTr("Easy") }]
            value: panel.rating || undefined
            onPicked: v => { panel.rating = v; panel.touched = true; panel.missing = false }
        }
    }
    AppText {
        visible: panel.missing
        Layout.fillWidth: true
        text: qsTr("How much did you remember? It decides when the topic comes back.")
        color: roles.danger
        small: true
        wrapMode: Text.Wrap
    }
    FormRow {
        label: qsTr("Time")
        AppField { id: time; objectName: "minutes"; implicitWidth: Ui.px(74); wrong: panel.spent < 1 || panel.spent > 960 }
        AppText { text: qsTr("min"); muted: true }
    }

    buttons: [
        AppButton { id: saveButton; objectName: "save"; primary: true; glyph: G.check; text: qsTr("Save"); key: "Enter"; onClicked: panel.accepted() },
        AppButton { visible: panel.second; text: qsTr("Save and attach mistakes"); key: "Ctrl+Enter"; onClicked: panel.acceptedSecond() },
        AppButton { visible: panel.editing; danger: true; glyph: G.remove; text: qsTr("Delete"); onClicked: { panel.close(); backend.removeSession(panel.form.session) } },
        AppButton { visible: panel.fromSession; quiet: true; text: qsTr("Discard this time"); onClicked: { panel.saved = true; panel.close(); backend.discardSession() } }
    ]
}
