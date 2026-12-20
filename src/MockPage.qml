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
            width: Math.min(scroll.width - Ui.px(10), Ui.px(760))
            spacing: Ui.px(14)
            AppText { Layout.fillWidth: true; text: page.form.title || ""; font.pixelSize: Ui.title; font.bold: true; wrapMode: Text.Wrap }
            AppText {
                Layout.fillWidth: true
                Layout.topMargin: -Ui.px(11)
                text: [page.form.detail, qsTr("about %1").arg(page.form.planned || "")].join(", ")
                muted: true
                wrapMode: Text.Wrap
            }
            Flow {
                Layout.fillWidth: true
                spacing: Ui.px(10)
                AppButton { text: qsTr("Copy the list"); key: "Ctrl+C"; onClicked: page.copy() }
                AppButton { visible: page.form.task > 0 && !backend.timer.active; primary: !page.answered; text: qsTr("Start the clock"); onClicked: backend.startTask(page.form.task) }
                AppText { visible: page.started; height: Ui.px(30); verticalAlignment: Text.AlignVCenter; text: Ui.clock(backend.timer.focusSecs); font.pixelSize: Math.round(Ui.base * 1.35) }
                AppButton { visible: page.started; text: backend.timer.paused ? qsTr("Resume") : qsTr("Pause"); onClicked: backend.timer.toggle() }
            }

            Repeater {
                model: page.subjects
                delegate: ColumnLayout {
                    id: block
                    required property var modelData
                    readonly property var mine: page.answers[modelData.subject] || {}
                    readonly property int given: (mine.correct || 0) + (mine.wrong || 0) + (mine.blank || 0)
                    property bool marking: false
                    Layout.fillWidth: true
                    spacing: Ui.px(7)
                    Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: roles.border }
                    GridLayout {
                        Layout.fillWidth: true
                        columns: Ui.narrow ? 1 : 2
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: Ui.px(2)
                            AppText { Layout.fillWidth: true; text: block.modelData.name; font.bold: true }
                            AppText { text: block.modelData.countText + (block.given && block.given !== block.modelData.count ? ", " + qsTr("%1 logged").arg(block.given) : ""); color: block.given && block.given !== block.modelData.count ? roles.warning : roles.textMuted; small: true }
                        }
                        Row {
                            spacing: Ui.px(8)
                            Repeater {
                                model: [{ name: "correct", hint: qsTr("right") }, { name: "wrong", hint: qsTr("wrong") }, { name: "blank", hint: qsTr("blank") }]
                                delegate: AppField {
                                    required property var modelData
                                    objectName: "mock-" + modelData.name
                                    implicitWidth: Ui.px(72)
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
                    AppButton { bare: true; text: block.marking ? qsTr("Close the topics") : (block.mine.weak || []).length ? qsTr("%Ln marked to review sooner", "", (block.mine.weak || []).length) : qsTr("Mark what went badly"); onClicked: block.marking = !block.marking }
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

            Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: roles.border }
            FormRow {
                label: qsTr("Time")
                AppField { id: time; objectName: "mockMinutes"; implicitWidth: Ui.px(74); wrong: page.spent < 1 || page.spent > 960 }
                AppText { text: qsTr("min"); muted: true }
            }
            AppText { Layout.fillWidth: true; visible: text !== ""; text: backend.mockScore(page.results); font.pixelSize: Math.round(Ui.base * 1.25); wrapMode: Text.Wrap }
            AppText { Layout.fillWidth: true; visible: page.asked && !page.answered; text: qsTr("Type the answers of at least one subject."); color: roles.danger; small: true }
            AppButton { primary: page.answered > 0; text: qsTr("Save"); key: "Ctrl+Enter"; onClicked: page.app.saveForm() }
        }
    }
}
