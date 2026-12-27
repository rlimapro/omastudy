import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// A mock exam: what to ask for in the question bank, and then the answers.
Item {
    id: page
    property var app
    property var form: ({})
    property var answers: ({})   // subject: { correct, wrong, blank, weak: [] }
    property bool asked: false
    property string note        // what Claude said of an imported result
    Connections {
        target: mockReader
        function onRead(found, minutes, note) {
            page.answers = Object.assign({}, page.answers, found)
            backend.setState("mockDraft", { task: page.form.task, date: backend.today.date, answers: page.answers })
            if (minutes > 0)
                time.text = minutes
            page.note = note
        }
    }
    readonly property var subjects: form.subjects || []
    readonly property bool started: backend.timer.active && form.task > 0 && backend.timer.taskId === form.task
    readonly property var results: subjects.map(s => Object.assign({ subject: s.subject, topics: s.topics, correct: 0, wrong: 0, blank: 0, weak: [] }, answers[s.subject] || {}))
    readonly property int answered: results.reduce((sum, r) => sum + r.correct + r.wrong + r.blank, 0)
    readonly property int spent: Ui.minutes(time.text)

    function openFor(task) {
        const fresh = backend.mockForm(task)
        if (!fresh.subjects || !fresh.subjects.length) {
            app.say(qsTr("There are no topics to ask about yet."))
            return false
        }
        // Coming back to the same one keeps what was typed.
        const draft = backend.state("mockDraft") || {}
        answers = draft.task === task && draft.date === backend.today.date ? draft.answers || {} : {}
        form = fresh
        note = ""
        time.text = fresh.minutes
        asked = false
        return true
    }
    function put(subject, name, value) {
        const all = Object.assign({}, answers)
        all[subject] = Object.assign({ correct: 0, wrong: 0, blank: 0, weak: [] }, all[subject] || {})
        all[subject][name] = value
        answers = all
        backend.setState("mockDraft", { task: form.task, date: backend.today.date, answers: answers })
    }
    function mark(subject, topic) {
        const weak = (answers[subject] || {}).weak || []
        if (weak.includes(topic))
            put(subject, "weak", weak.filter(t => t !== topic))
        else if (weak.length < 3)
            put(subject, "weak", weak.concat([topic]))
        else
            app.say(qsTr("Up to three for each subject."))
    }
    function save() {
        asked = true
        if (!answered || spent < 1 || spent > 960)
            return false
        if (!backend.saveMock(Object.assign({}, form, { minutes: spent, results: results })))
            return false
        backend.setState("mockDraft", {})
        answers = {}
        return true
    }
    function copy() {
        clipboard.text = form.text
        clipboard.selectAll()
        clipboard.copy()
        app.say(qsTr("Copied. Use it to build the exam in your question bank."))
    }
    TextEdit { id: clipboard; visible: false; textFormat: TextEdit.PlainText }

    Flickable {
        id: scroll
        anchors.fill: parent
        anchors.margins: Ui.margin
        anchors.bottomMargin: 0
        anchors.rightMargin: Ui.margin - gutter  // the scroll bar stays out of the column
        readonly property int gutter: Ui.px(12)
        contentHeight: column.implicitHeight + Ui.margin
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        ScrollBar.vertical: ScrollMark {}
        readonly property Item reached: Window.activeFocusItem
        onReachedChanged: {
            for (let i = reached; i && page.visible; i = i.parent)
                if (i === column) {
                    const y = reached.mapToItem(column, 0, 0).y
                    contentY = Math.max(0, Math.min(Math.max(0, contentHeight - height), y < contentY ? y - Ui.px(40) : Math.max(contentY, y + reached.height - height + Ui.px(40))))
                    return
                }
        }

        ColumnLayout {
            id: column
            x: Math.max(0, (scroll.width - scroll.gutter - width) / 2)
            width: scroll.width - scroll.gutter
            spacing: Ui.px(16)
            PageHead {
                eyebrow: qsTr("Mock exam")
                title: page.form.title || ""
                subtitle: [page.form.detail, qsTr("about %1").arg(page.form.planned || "")].join(", ")
                AppText { visible: page.started; height: Ui.px(32); verticalAlignment: Text.AlignVCenter; text: Ui.clock(backend.timer.focusSecs); font.family: Ui.displayFamily; font.weight: Font.DemiBold; font.pixelSize: Math.round(Ui.unit * 1.5) }
                AppButton { visible: page.started; glyph: backend.timer.paused ? G.play : G.pause; text: backend.timer.paused ? qsTr("Resume") : qsTr("Pause"); onClicked: backend.timer.toggle() }
                AppButton { quiet: true; glyph: G.document; text: qsTr("Copy the list"); key: "Ctrl+C"; onClicked: page.copy() }
                AppButton { visible: page.form.task > 0 && !backend.timer.active; primary: !page.answered; glyph: G.play; text: qsTr("Start the clock"); onClicked: backend.startTask(page.form.task) }
            }

            // A mock exam taken elsewhere: its result, read by Claude, fills
            // the form below, to check before saving.
            Card {
                Layout.fillWidth: true
                padding: Ui.px(18)
                spacing: Ui.px(10)
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Ui.px(14)
                    Rectangle {
                        implicitWidth: Ui.px(40); implicitHeight: implicitWidth; radius: Ui.corner + 2
                        color: Qt.alpha(roles.accent, .12)
                        Icon { anchors.centerIn: parent; glyph: G.upload; size: Ui.base + 2; color: roles.accent }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: Ui.px(2)
                        RowLayout {
                            spacing: Ui.px(6)
                            AppText { text: qsTr("Took it on another site?"); font.weight: Font.DemiBold }
                            HelpTip { body: qsTr("Choose the PDF of the result: the report, or the answer sheet with the topics. It is read here, and only its text goes to Claude, who fills in the right, wrong and blank of each subject and marks the topics that went worst, to be reviewed sooner. Check them before saving.") }
                        }
                        AppText { Layout.fillWidth: true; text: page.note || qsTr("Import its result and the form fills itself."); muted: page.note === ""; small: true; wrapMode: Text.Wrap }
                    }
                    AppButton { visible: !mockReader.busy; primary: !page.answered; glyph: G.pdf; text: qsTr("Import the result"); onClicked: mockReader.choose(page.subjects) }
                    AppButton { visible: mockReader.busy && !examImport.mine; text: qsTr("Cancel"); onClicked: mockReader.cancel() }
                }
                Loading { Layout.fillWidth: true; visible: running; running: mockReader.busy && !examImport.mine; kind: "mock-read"; guess: 40; name: qsTr("Claude is reading the result") }
                AppText { Layout.fillWidth: true; visible: mockReader.problem !== ""; text: mockReader.problem; color: roles.danger; small: true; wrapMode: Text.Wrap }
            }

            ExamImport { id: examImport; Layout.fillWidth: true; host: page }

            Repeater {
                model: page.subjects
                delegate: Card {
                    id: block
                    required property var modelData
                    readonly property var mine: page.answers[modelData.subject] || {}
                    readonly property int given: (mine.correct || 0) + (mine.wrong || 0) + (mine.blank || 0)
                    property bool marking: false
                    Layout.fillWidth: true
                    spacing: Ui.px(10)
                    padding: Ui.px(20)
                    GridLayout {
                        Layout.fillWidth: true
                        columns: Ui.narrow ? 1 : 2
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: Ui.px(2)
                            AppText { Layout.fillWidth: true; text: block.modelData.name; font.weight: Font.DemiBold; font.pixelSize: Ui.base + 1 }
                            AppText { text: block.modelData.countText + (block.given && block.given !== block.modelData.count ? ", " + qsTr("%1 logged").arg(block.given) : ""); color: block.given && block.given !== block.modelData.count ? roles.warning : roles.textMuted; small: true }
                        }
                        Row {
                            spacing: Ui.px(8)
                            Repeater {
                                model: [{ name: "correct", hint: qsTr("right") }, { name: "wrong", hint: qsTr("wrong") }, { name: "blank", hint: qsTr("blank") }]
                                delegate: AppField {
                                    required property var modelData
                                    objectName: "mock-" + modelData.name
                                    implicitWidth: Ui.px(88)
                                    placeholderText: modelData.hint
                                    Accessible.name: block.modelData.name + ", " + modelData.hint
                                    validator: IntValidator { bottom: 0; top: 500 }
                                    text: block.mine[modelData.name] || ""
                                    onTextEdited: page.put(block.modelData.subject, modelData.name, Number(text) || 0)
                                }
                            }
                        }
                    }
                    AppText { Layout.fillWidth: true; visible: !block.marking; text: block.modelData.names; muted: true; small: true; elide: Text.ElideRight; wrapMode: Text.Wrap; maximumLineCount: 2 }
                    AppButton { bare: true; glyph: block.marking ? G.close : G.flag; text: block.marking ? qsTr("Close the topics") : (block.mine.weak || []).length ? qsTr("%Ln marked to review sooner", "", (block.mine.weak || []).length) : qsTr("Mark what went badly"); onClicked: block.marking = !block.marking }
                    Flow {
                        visible: block.marking
                        Layout.fillWidth: true
                        spacing: Ui.px(6)
                        Repeater {
                            model: block.marking ? block.modelData.topics : []
                            delegate: AppButton {
                                required property var modelData
                                primary: (block.mine.weak || []).includes(modelData.topic)
                                text: modelData.name
                                onClicked: page.mark(block.modelData.subject, modelData.topic)
                            }
                        }
                    }
                }
            }

            Card {
            accented: page.answered > 0
            FormRow {
                label: qsTr("Time")
                AppField { id: time; objectName: "mockMinutes"; implicitWidth: Ui.px(74); wrong: page.spent < 1 || page.spent > 960 }
                AppText { text: qsTr("min"); muted: true }
            }
            AppText { Layout.fillWidth: true; visible: text !== ""; text: backend.mockScore(page.results); font.pixelSize: Math.round(Ui.base * 1.25); wrapMode: Text.Wrap }
            AppText { Layout.fillWidth: true; visible: page.asked && !page.answered; text: qsTr("Type the answers of at least one subject."); color: roles.danger; small: true }
            AppButton { primary: page.answered > 0; glyph: G.check; text: qsTr("Save"); key: "Ctrl+Enter"; onClicked: page.app.saveForm() }
            }
        }
    }
}
