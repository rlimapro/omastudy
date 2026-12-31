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
    // Questions done after the day's focuses: optional time, no turn of the cycle.
    readonly property bool extra: form.extra || false
    readonly property bool own: (form.task || 0) === 0 && !editing && !extra
    readonly property int right: Number(correct.text) || 0
    readonly property int wrongs: Number(wrong.text) || 0
    readonly property int blanks: Number(blank.text) || 0
    readonly property int total: right + wrongs + blanks
    readonly property int spent: extra && time.text.trim() === "" ? 0 : Ui.minutes(time.text)
    readonly property bool timeWrong: extra ? spent < 0 || spent > 960 : spent < 1 || spent > 960
    readonly property string date: own ? day.iso : form.date || ""
    // The topic's notebooks elsewhere: the wrong ones done again come first.
    readonly property bool practising: (form.topic || 0) > 0 && (kind === "questions" || kind === "review")
    readonly property var bank: opened && (form.topic || 0) > 0 ? backend.topicBank(form.topic) : ({})
    readonly property int again: Number(redoneWrong.text) || 0
    // Theory may be asked for again once the topic has moved past it.
    readonly property bool canAskHere: (form.topic || 0) > 0 && (bank.canAsk || false) && note.text.trim() !== "" && !editing && kind !== "theory"
    readonly property var need: {
        if (!opened)
            return { needed: false, suggested: 0 }
        return backend.ratingFor(result(0))
    }
    onNeedChanged: if (!touched) rating = need.suggested || 0

    title: form.title || ""
    // A log already saved says so: what is changed here replaces it.
    subtitle: [extra ? qsTr("%1 · extra questions, outside the focuses").arg(form.subject || "") : form.subject || "",
               editing && form.editingAt ? qsTr("editing the log of %1").arg(form.editingAt) : ""].filter(t => t).join(" · ")
    firstFocus: kind === "questions" ? correct : kind === "review" ? recall : saveButton

    function result(chosen) {
        return Object.assign({}, form, { kind: kind, minutes: spent, correct: right, wrong: wrongs, blank: blanks, rating: chosen, theoryDone: finished.checked, date: date },
                             practising ? { redone: redone.text, redoneWrong: redoneWrong.text, newErrors: newErrors.text } : {},
                             (form.topic || 0) > 0 ? { note: note.text, askTheory: askBox.checked && canAskHere ? 1 : 0 } : {})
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
        day.text = backend.dateText(values.date)
        // At its planned length the theory is likely over, but only the user
        // says so: the box comes unticked, with the question.
        finished.checked = (values.theoryDone || false) && !values.goalReached
        askBox.checked = false
        askQuestions = (values.correct || 0) + (values.wrong || 0) + (values.blank || 0) > 0
        rating = values.rating || 0
        touched = rating > 0
        redone.text = values.redone !== undefined ? values.redone : ""
        redoneWrong.text = values.redoneWrong !== undefined ? values.redoneWrong : ""
        newErrors.text = values.newErrors !== undefined ? values.newErrors : ""
        note.text = values.note || ""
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
        if (extra && total < 1) {
            correct.forceActiveFocus()
            return
        }
        if (timeWrong) {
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
            // Wrong again on the second pass: worth a card, as the user says.
            const cards = practising && !editing ? again : 0
            const cardTopic = form.topic
            close()
            app.logged()
            if (topic)
                app.attach(topic, 0)
            else if (cards > 0)
                app.cardsFor(cardTopic, cards)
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

    // The planned length is reached: is the theory over?
    Rectangle {
        visible: finished.visible && (panel.form.goalReached || false)
        Layout.fillWidth: true
        implicitHeight: goalRow.implicitHeight + Ui.px(20)
        radius: Ui.corner
        color: Qt.alpha(roles.kindTheory, .1)
        border.width: 1
        border.color: Qt.alpha(roles.kindTheory, .3)
        RowLayout {
            id: goalRow
            anchors.fill: parent
            anchors.margins: Ui.px(10)
            anchors.leftMargin: Ui.px(12)
            spacing: Ui.px(10)
            Icon { glyph: G.flag; color: roles.kindTheory; size: Ui.base + 2; Layout.alignment: Qt.AlignVCenter }
            AppText {
                Layout.fillWidth: true
                text: qsTr("You reached the %1 min planned for this theory. Is it over?").arg(panel.form.theoryGoal || 0)
                font.weight: Font.DemiBold
                wrapMode: Text.Wrap
            }
            HelpTip {
                title: qsTr("Theory over?")
                body: qsTr("The planned minutes are an estimate from the topic's weight and your level. Tick it when you have seen what you meant to: questions come next. Unticked, the topic keeps one focus of theory at a time until you say it is over.")
            }
        }
    }
    AppCheck {
        id: finished
        visible: panel.kind === "lesson" || panel.kind === "theory" && !panel.form.reinforce
        text: panel.kind === "lesson" ? (checked ? qsTr("Lesson finished: the next one comes next time") : qsTr("Lesson finished. Unchecked, it goes on next time.")) : panel.form.goalReached ? (checked ? qsTr("Yes, it is over: questions come next") : qsTr("Yes, it is over")) : checked ? qsTr("Theory finished: questions come next") : qsTr("Theory finished. Unchecked, the topic goes on next time.")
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
    // New questions and the notebook's redone, counted apart: on a question
    // day the new ones lead, in a review the notebook does.
    GridLayout {
        Layout.fillWidth: true
        columns: 1
        rowSpacing: Ui.px(12)
    FormRow {
        Layout.row: panel.kind === "review" ? 1 : 0
        visible: panel.kind === "questions" || panel.kind === "review" || panel.kind === "theory" && panel.askQuestions
        label: panel.kind === "questions" ? qsTr("New questions") : panel.kind === "review" ? qsTr("New questions, if there was time") : qsTr("Questions, if any")
        AppField { id: correct; objectName: "correct"; Layout.fillWidth: true; Layout.preferredWidth: 1; placeholderText: qsTr("right"); validator: IntValidator { bottom: 0; top: 999 } }
        AppField { id: wrong; objectName: "wrong"; Layout.fillWidth: true; Layout.preferredWidth: 1; placeholderText: qsTr("wrong"); validator: IntValidator { bottom: 0; top: 999 } }
        AppField { id: blank; objectName: "blank"; Layout.fillWidth: true; Layout.preferredWidth: 1; placeholderText: qsTr("blank"); validator: IntValidator { bottom: 0; top: 999 } }
        // Keeps the columns under the notebook's, which has a "?".
        Item { visible: panel.practising; implicitWidth: notebookHelp.implicitWidth; implicitHeight: 1 }
    }
    FormRow {
        Layout.row: panel.kind === "review" ? 0 : 1
        visible: panel.practising
        label: panel.kind === "review" ? qsTr("Mistakes notebook") : qsTr("Redone from the notebook, if any")
        AppField { id: redone; objectName: "redone"; Layout.fillWidth: true; Layout.preferredWidth: 1; placeholderText: qsTr("redone"); validator: IntValidator { bottom: 0; top: 999 } }
        AppField { id: redoneWrong; objectName: "redoneWrong"; Layout.fillWidth: true; Layout.preferredWidth: 1; placeholderText: qsTr("wrong again"); enabled: (Number(redone.text) || 0) > 0; validator: IntValidator { bottom: 0; top: 999 } }
        AppField { id: newErrors; objectName: "newErrors"; Layout.fillWidth: true; Layout.preferredWidth: 1; placeholderText: qsTr("new ones"); validator: IntValidator { bottom: 0; top: 999 } }
        HelpTip { id: notebookHelp; title: qsTr("Mistakes notebook"); body: qsTr("Counts of your own mistakes notebook, such as the one in your question bank; only the numbers are kept here. Redone: the ones you did again, before any new question; they are counted apart from the new questions, so write each one once. Wrong again: those you missed once more; Save offers a card for each. New ones: new questions you got wrong today. Take one out of your notebook only when you got it right and can say why; a lucky or remembered answer stays for the next review. To keep a question here, so it comes back in reviews and Claude can use it, use Save and attach mistakes instead: then no cards are offered, make them later in the Notebook.") }
    }
    }
    // A second review the same day is likely questions done apart: say so,
    // and offer them as extra questions, which make no review of their own.
    Rectangle {
        objectName: "reviewedToday"
        visible: panel.own && panel.kind === "review" && panel.opened && backend.reviewedOn(panel.form.topic || 0, panel.date)
        Layout.fillWidth: true
        implicitHeight: notice.implicitHeight + Ui.px(24)
        radius: Ui.radius
        color: Qt.alpha(roles.warning, .08)
        border.width: 1
        border.color: Qt.alpha(roles.warning, .3)
        RowLayout {
            id: notice
            anchors.fill: parent
            anchors.margins: Ui.px(12)
            spacing: Ui.px(10)
            Icon { glyph: G.alert; size: Ui.base; color: roles.warning; Layout.alignment: Qt.AlignTop }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: Ui.px(8)
                AppText { Layout.fillWidth: true; text: qsTr("This topic was already reviewed on this day. Questions done apart go in as extra questions, without another review."); small: true; wrapMode: Text.Wrap }
                AppButton {
                    objectName: "asExtra"
                    text: qsTr("Log as extra questions")
                    onClicked: {
                        const values = backend.logFormForExtra(panel.form.topic)
                        values.correct = panel.right
                        values.wrong = panel.wrongs
                        values.blank = panel.blanks
                        panel.openFor(values, false)
                    }
                }
            }
        }
    }
    AppText {
        visible: panel.practising && (panel.bank.errors || 0) > 0 && redone.text === ""
        Layout.fillWidth: true
        text: qsTr("%Ln waiting in the mistakes notebook: do them first.", "", panel.bank.errors || 0)
        muted: true
        small: true
        wrapMode: Text.Wrap
    }
    // The first rating starts the reviews: it is about the whole topic.
    RowLayout {
        visible: panel.need.needed && (panel.need.first || false)
        Layout.fillWidth: true
        spacing: Ui.px(8)
        AppText {
            Layout.fillWidth: true
            text: qsTr("%1 enters the reviews: how well do you know it?").arg(panel.form.title || "")
            font.weight: Font.DemiBold
            wrapMode: Text.Wrap
        }
        HelpTip {
            title: qsTr("Into the reviews")
            body: qsTr("The topic has had its theory and its practice, so it now comes back in spaced reviews. Rate the whole topic as you feel it today, not only this focus: the lower, the sooner it returns. The suggestion comes from your answers.")
        }
    }
    FormRow {
        visible: panel.need.needed
        label: panel.need.first ? qsTr("Mastery") : qsTr("Recall")
        Choice {
            id: recall
            objectName: "recall"
            Layout.fillWidth: true
            numbered: true
            label: qsTr("Recall")
            options: panel.need.first ? [{ value: 1, text: qsTr("Weak") }, { value: 2, text: qsTr("Fair") }, { value: 3, text: qsTr("Good") }, { value: 4, text: qsTr("Strong") }]
                                      : [{ value: 1, text: qsTr("Forgot") }, { value: 2, text: qsTr("Hard") }, { value: 3, text: qsTr("Good") }, { value: 4, text: qsTr("Easy") }]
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
        visible: (panel.form.topic || 0) > 0
        label: qsTr("Next time")
        AppField { id: note; objectName: "note"; Layout.fillWidth: true; placeholderText: qsTr("A word for when this topic comes back (optional)"); maximumLength: 300 }
        HelpTip {
            title: qsTr("Next time")
            body: qsTr("Stays with the topic until you change it here or on its page. It shows the next time the topic comes on another day, or in the theory you ask for.")
        }
    }
    RowLayout {
        visible: panel.canAskHere
        Layout.fillWidth: true
        spacing: Ui.px(8)
        AppCheck {
            id: askBox
            objectName: "askTheory"
            Layout.fillWidth: true
            text: qsTr("Ask for a focus of theory for this")
        }
        HelpTip {
            title: qsTr("Theory again")
            body: qsTr("For when the questions show something you want to study properly. The topic gets a focus of theory the next time its subject comes, with this note; its reviews wait until then and go on afterwards.")
        }
    }
    FormRow {
        label: panel.extra ? qsTr("Time spent") : qsTr("Time")
        AppField { id: time; objectName: "minutes"; implicitWidth: Ui.px(panel.extra ? 96 : 74); wrong: panel.timeWrong; placeholderText: panel.extra ? qsTr("optional") : "" }
        AppText { text: qsTr("min"); muted: true }
        HelpTip { visible: panel.extra; title: qsTr("Extra time"); body: qsTr("Counts in your hours and keeps the streak, but not as focus: the cycle and the plan stay as they are.") }
    }

    buttons: [
        AppButton { id: saveButton; objectName: "save"; primary: true; glyph: G.check; text: qsTr("Save"); key: "Enter"; onClicked: panel.accepted() },
        AppButton { visible: panel.second; text: qsTr("Save and attach mistakes"); key: "Ctrl+Enter"; onClicked: panel.acceptedSecond() },
        AppButton { visible: panel.editing; danger: true; glyph: G.remove; text: qsTr("Delete"); onClicked: { panel.close(); backend.removeSession(panel.form.session) } },
        AppButton { visible: panel.fromSession; quiet: true; text: qsTr("Discard this time"); onClicked: { panel.saved = true; panel.close(); backend.discardSession() } }
    ]
}
