import QtQuick
import QtQuick.Layouts

// The exam itself, solved on a PDF: Claude tells each question's subject and
// topic, the answer marked and the key when the PDF has one; the key typed
// here fills what the PDF lacks. Each question is checked here before it
// fills the form below.
Card {
    id: card
    property var host                 // the MockPage
    property string marking: "text"
    property bool mine: false         // the reader is busy with this, not the result
    property var rows: []             // [{ number, subject, subjectName, outside, topic, topicName, marked, key }]
    property string keyFrom: ""
    property bool marksFound: true
    property string note: ""
    readonly property var all: backend.mockSubjectsAll()
    readonly property int count: Number(questions.text) || 0
    readonly property bool ready: count > 0 && count <= 300
    padding: Ui.px(18)
    spacing: Ui.px(12)

    Connections {
        target: mockReader
        function onExamRead(found, keyFrom, marksFound, note) {
            card.rows = found
            card.keyFrom = keyFrom
            card.marksFound = marksFound
            card.note = note
            card.mine = false
        }
    }
    Connections {
        target: mockReader
        function onChanged() { if (!mockReader.busy) card.mine = false }
    }

    function edit(i, name, value) {
        const list = rows.slice()
        list[i] = Object.assign({}, list[i])
        list[i][name] = value
        if (name === "subject") {
            const s = all.find(x => x.subject === value)
            list[i].subjectName = s ? s.name : ""
            list[i].topic = 0
            list[i].topicName = ""
        }
        rows = list
    }
    function result(r) {
        if (!r.marked)
            return "blank"
        if (!r.key)
            return "unknown"
        return r.marked === r.key ? "right" : "wrong"
    }
    readonly property int unknown: rows.filter(r => result(r) === "unknown").length
    readonly property int outside: rows.filter(r => !r.subject).length
    readonly property var boards: [...new Set(rows.map(r => r.board || "").filter(b => b))]
    // By subject, with the topics that went worst marked to come back sooner.
    function totals() {
        const by = {}
        for (const r of rows) {
            if (!r.subject)
                continue
            const s = by[r.subject] || (by[r.subject] = { correct: 0, wrong: 0, blank: 0, weak: [], byTopic: {} })
            const k = result(r) === "right" ? "correct" : result(r) === "wrong" ? "wrong" : "blank"
            s[k] += 1
            // Kept by topic and board: either may be missing, not both.
            if (r.topic || r.board) {
                const id = r.topic + "|" + (r.board || "")
                const t = s.byTopic[id] || (s.byTopic[id] = { topic: r.topic, board: r.board || "", correct: 0, wrong: 0, blank: 0 })
                t[k] += 1
            }
        }
        for (const id in by) {
            const parts = Object.values(by[id].byTopic)
            by[id].byTopic = parts
            const wrong = {}, right = {}
            for (const t of parts)
                if (t.topic) {
                    wrong[t.topic] = (wrong[t.topic] || 0) + t.wrong
                    right[t.topic] = (right[t.topic] || 0) + t.correct
                }
            by[id].weak = Object.keys(wrong).filter(t => wrong[t] > 0).sort((a, b) => wrong[b] - wrong[a] || right[a] - right[b]).slice(0, 3).map(Number)
        }
        return by
    }
    function apply() {
        const by = totals()
        // A subject the form didn't ask about still counts: it joins the form.
        const subjects = (host.form.subjects || []).slice()
        for (const id in by)
            if (!subjects.some(s => String(s.subject) === String(id))) {
                const extra = all.find(s => String(s.subject) === String(id))
                if (extra)
                    subjects.push(Object.assign({}, extra, { count: by[id].correct + by[id].wrong + by[id].blank,
                                                             countText: qsTr("%Ln questions", "", by[id].correct + by[id].wrong + by[id].blank) }))
            }
        host.form = Object.assign({}, host.form, { subjects: subjects, outside: outside })
        host.answers = by
        backend.setState("mockDraft", { task: host.form.task, date: backend.today.date, answers: host.answers })
        host.note = note
        rows = []
        app.say(qsTr("The form below is filled in. Check it and save."))
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Ui.px(14)
        Rectangle {
            implicitWidth: Ui.px(40); implicitHeight: implicitWidth; radius: Ui.corner + 2
            color: Qt.alpha(roles.kindQuestions, .12)
            Icon { anchors.centerIn: parent; glyph: G.pdf; size: Ui.base + 2; color: roles.kindQuestions }
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: Ui.px(2)
            RowLayout {
                spacing: Ui.px(6)
                AppText { text: qsTr("Solved the exam on a PDF?"); font.weight: Font.DemiBold }
                HelpTip {
                    title: qsTr("The solved exam")
                    body: qsTr("Choose the PDF of the exam with your answers marked on it: it can be an old exam of another contest. Claude reads it and tells, question by question, the subject and topic of the plan it belongs to, the answer you marked and the key, when the PDF has one. Questions of subjects outside the plan are counted apart and left out of every measure. You check each question before it fills the form.")
                }
            }
            AppText { Layout.fillWidth: true; text: qsTr("Each question is sorted into your subjects and topics."); muted: true; small: true; wrapMode: Text.Wrap }
        }
    }

    GridLayout {
        Layout.fillWidth: true
        visible: card.rows.length === 0
        columns: Ui.narrow ? 1 : 2
        columnSpacing: Ui.px(14)
        rowSpacing: Ui.px(10)
        FormRow {
            label: qsTr("Questions")
            AppField {
                id: questions
                objectName: "examQuestions"
                implicitWidth: Ui.px(74)
                validator: IntValidator { bottom: 1; top: 300 }
                placeholderText: "60"
            }
        }
        FormRow {
            label: qsTr("Key")
            AppField {
                id: keyField
                objectName: "examKey"
                Layout.fillWidth: true
                placeholderText: qsTr("Optional: 1-C 2-A 3-E… or CAE…")
            }
            HelpTip {
                title: qsTr("The key")
                body: qsTr("Optional. If the PDF has the key, in the end or by each question, Claude uses it. If it doesn't, this one is used. Numbered (1-C 2-A) or only the letters in order (CAEBD); for right-or-wrong exams, C and E.")
            }
        }
        FormRow {
            label: qsTr("Board")
            AppField {
                id: boardField
                objectName: "examBoard"
                Layout.fillWidth: true
                maximumLength: 40
                placeholderText: qsTr("Optional: FGV, Cebraspe…")
            }
            HelpTip {
                title: qsTr("The board")
                body: qsTr("Optional, for an old exam of one board. When the PDF tells the board of each question, as a TEC notebook does, Claude reads it there and this one only fills what it lacks. Your rate by board shows in Progress.")
            }
        }
    }
    ColumnLayout {
        Layout.fillWidth: true
        visible: card.rows.length === 0
        spacing: Ui.px(6)
        RowLayout {
            spacing: Ui.px(6)
            AppText { text: qsTr("How I marked my answers"); small: true; font.weight: Font.DemiBold }
            HelpTip {
                title: qsTr("How you marked")
                body: qsTr("In writing: you typed the answer by the question or in a list (\"Answer: C\"), the cheapest and surest. Highlight or note: made in a PDF reader; the app reads which words you highlighted. By hand: drawn or written on the page, or a scan; Claude looks at pictures of the pages, which costs much more of your plan and may misread. Not sure: the text and the notes are sent, without pictures.")
            }
        }
        Choice {
            Layout.fillWidth: true
            label: qsTr("How I marked my answers")
            options: [{ value: "text", text: qsTr("In writing") }, { value: "highlight", text: qsTr("Highlight or note") },
                      { value: "handwriting", text: qsTr("By hand") }, { value: "unknown", text: qsTr("Not sure") }]
            value: card.marking
            onPicked: v => card.marking = v
        }
        AppField {
            id: how
            objectName: "examHow"
            Layout.fillWidth: true
            maximumLength: 600
            placeholderText: qsTr("In your words, how to find your answer: e.g. I wrote \"R: C\" under each question")
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: Ui.px(10)
            AppText {
                Layout.fillWidth: true
                visible: card.marking === "handwriting"
                text: qsTr("Pictures of up to %1 pages go to Claude: it takes a while and more of your plan.").arg(40)
                color: roles.warning; small: true; wrapMode: Text.Wrap
            }
            Item { Layout.fillWidth: card.marking !== "handwriting" }
            AppButton {
                visible: !mockReader.busy
                enabled: card.ready
                primary: card.ready
                glyph: G.pdf
                text: qsTr("Choose the PDF")
                onClicked: {
                    card.mine = true
                    mockReader.chooseExam(card.all, { questions: card.count, key: keyField.text, board: boardField.text, marking: card.marking, how: how.text })
                }
            }
            AppButton { visible: mockReader.busy && card.mine; text: qsTr("Cancel"); onClicked: mockReader.cancel() }
        }
    }
    Loading { Layout.fillWidth: true; visible: running; running: mockReader.busy && card.mine; kind: "mock-exam"; guess: card.marking === "handwriting" ? 240 : 90; name: qsTr("Claude is reading the exam") }

    // The check, question by question.
    ColumnLayout {
        Layout.fillWidth: true
        visible: card.rows.length > 0
        spacing: Ui.px(8)
        Flow {
            Layout.fillWidth: true
            spacing: Ui.px(8)
            Pill { text: card.keyFrom === "pdf" ? qsTr("Key from the PDF") : card.keyFrom === "typed" ? qsTr("Key you typed") : card.keyFrom === "both" ? qsTr("Key from the PDF and yours") : qsTr("No key"); ink: card.keyFrom === "none" ? roles.warning : roles.accent }
            Pill { visible: card.boards.length > 0; text: card.boards.length === 1 ? card.boards[0] : qsTr("%Ln boards", "", card.boards.length); ink: roles.textMuted }
            Pill { visible: card.outside > 0; text: qsTr("%Ln outside the plan", "", card.outside); ink: roles.textMuted }
            Pill { visible: card.unknown > 0; text: qsTr("%Ln without a key", "", card.unknown); ink: roles.warning }
            Pill { visible: card.rows.length !== card.count; text: qsTr("%1 found, %2 expected").arg(card.rows.length).arg(card.count); ink: roles.warning }
        }
        AppText { Layout.fillWidth: true; visible: !card.marksFound; text: qsTr("Claude couldn't find your marks in most questions. Check them, or try another way of marking."); color: roles.warning; small: true; wrapMode: Text.Wrap }
        AppText { Layout.fillWidth: true; visible: card.note !== ""; text: card.note; muted: true; small: true; wrapMode: Text.Wrap; textFormat: Text.PlainText }

        RowLayout {
            Layout.fillWidth: true
            spacing: Ui.px(8)
            AppText { Layout.preferredWidth: Ui.px(34); text: "#"; muted: true; small: true; horizontalAlignment: Text.AlignRight }
            AppText { Layout.preferredWidth: Ui.px(210); text: qsTr("Subject"); muted: true; small: true }
            AppText { Layout.fillWidth: true; text: qsTr("Topic"); muted: true; small: true }
            AppText { Layout.preferredWidth: Ui.px(96); visible: card.boards.length > 1; text: qsTr("Board"); muted: true; small: true }
            AppText { Layout.preferredWidth: Ui.px(44); text: qsTr("Mine"); muted: true; small: true; horizontalAlignment: Text.AlignHCenter }
            AppText { Layout.preferredWidth: Ui.px(44); text: qsTr("Key"); muted: true; small: true; horizontalAlignment: Text.AlignHCenter }
            Item { Layout.preferredWidth: Ui.px(20) }
        }
        Repeater {
            model: card.rows
            delegate: RowLayout {
                id: line
                required property var modelData
                required property int index
                readonly property string outcome: modelData.subject ? card.result(modelData) : "outside"
                Layout.fillWidth: true
                spacing: Ui.px(8)
                AppText { Layout.preferredWidth: Ui.px(34); text: line.modelData.number; font.weight: Font.DemiBold; horizontalAlignment: Text.AlignRight }
                Select {
                    Layout.preferredWidth: Ui.px(210)
                    placeholder: line.modelData.outside ? qsTr("Outside: %1").arg(line.modelData.outside) : qsTr("Outside the plan")
                    options: [{ value: 0, text: line.modelData.outside ? qsTr("Outside: %1").arg(line.modelData.outside) : qsTr("Outside the plan") }]
                             .concat(card.all.map(s => ({ value: s.subject, text: s.name })))
                    value: line.modelData.subject
                    onPicked: v => card.edit(line.index, "subject", v)
                }
                Select {
                    Layout.fillWidth: true
                    enabled: line.modelData.subject > 0
                    placeholder: qsTr("No topic")
                    options: [{ value: 0, text: qsTr("No topic") }].concat(((card.all.find(s => s.subject === line.modelData.subject) || {}).topics || []).map(t => ({ value: t.topic, text: t.name })))
                    value: line.modelData.topic
                    onPicked: v => card.edit(line.index, "topic", v)
                }
                AppField {
                    Layout.preferredWidth: Ui.px(96)
                    visible: card.boards.length > 1
                    placeholderText: "–"
                    maximumLength: 40
                    Accessible.name: qsTr("Board of question %1").arg(line.modelData.number)
                    text: line.modelData.board || ""
                    onTextEdited: card.edit(line.index, "board", text)
                }
                AppField {
                    implicitWidth: Ui.px(44)
                    Layout.preferredWidth: Ui.px(44)
                    placeholderText: "–"
                    Accessible.name: qsTr("Marked in question %1").arg(line.modelData.number)
                    maximumLength: 1
                    text: line.modelData.marked || ""
                    onTextEdited: card.edit(line.index, "marked", text.toUpperCase())
                }
                AppField {
                    implicitWidth: Ui.px(44)
                    Layout.preferredWidth: Ui.px(44)
                    placeholderText: "?"
                    Accessible.name: qsTr("Key of question %1").arg(line.modelData.number)
                    maximumLength: 1
                    text: line.modelData.key || ""
                    onTextEdited: card.edit(line.index, "key", text.toUpperCase())
                }
                Icon {
                    Layout.preferredWidth: Ui.px(20)
                    glyph: line.outcome === "right" ? G.check : line.outcome === "wrong" ? G.close : line.outcome === "unknown" ? G.info : ""
                    color: line.outcome === "right" ? roles.success : line.outcome === "wrong" ? roles.danger : roles.warning
                    AppText { anchors.centerIn: parent; visible: line.outcome === "blank" || line.outcome === "outside"; text: "–"; muted: true }
                    size: Ui.base
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: Ui.px(10)
            AppText {
                Layout.fillWidth: true
                text: qsTr("Questions with no key count as blank.")
                visible: card.unknown > 0
                muted: true; small: true; wrapMode: Text.Wrap
            }
            Item { Layout.fillWidth: card.unknown === 0 }
            AppButton { bare: true; text: qsTr("Discard"); onClicked: card.rows = [] }
            AppButton { primary: true; glyph: G.check; text: qsTr("Fill the form"); onClicked: card.apply() }
        }
    }
}
