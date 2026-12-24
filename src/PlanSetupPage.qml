import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Item {
    id: page
    property var app
    property bool dated: false

    function load() {
        form.load(backend.plan)
        length.text = backend.plan.minutes || ""
        penalty.text = backend.plan.penalty ? String(backend.plan.penalty).replace(".", Qt.locale().decimalPoint) : ""
        table.reset()
        essayList.clear()
        for (const one of backend.plan.essays || [])
            essayList.append({ part: one.id, name: one.name, lines: String(one.lines), points: written(one.points) })
    }
    function noticeIsOut() { form.noticeIsOut() }
    function written(value) { return String(value).replace(".", Qt.locale().decimalPoint) }
    function read(text) { return Number(text.replace(",", ".")) || 0 }
    function save() {
        form.asked = true
        if (!form.valid)
            return false
        const dates = form.values.start !== backend.plan.start || form.values.exam !== backend.plan.exam
        const subjects = [], essays = []
        for (let i = 0; i < rows.count; ++i) {
            const line = rows.itemAt(i)
            subjects.push({ subject: line.row.subject, questions: line.count, points: line.points })
        }
        for (let i = 0; i < essayList.count; ++i) {
            const one = essayList.get(i)
            essays.push({ id: one.part, name: one.name, lines: Number(one.lines) || 0, points: read(one.points) })
        }
        if (!backend.updatePlan(Object.assign({}, form.values, { minutes: Math.max(0, Ui.minutes(length.text)), penalty: read(penalty.text), subjects: subjects, essays: essays })))
            return false
        if (dates)
            app.say(qsTr("Saved. A new cycle starts tomorrow; your progress stays."))
        else
            app.say(qsTr("Saved."))
        return true
    }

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

        ColumnLayout {
            id: column
            width: Math.min(scroll.width - scroll.gutter, Ui.px(900))
            spacing: Ui.px(18)
            x: Math.max(0, (scroll.width - scroll.gutter - width) / 2)
            PageHead {
                eyebrow: backend.plan.name || ""
                title: qsTr("Plan settings")
                Layout.bottomMargin: Ui.px(8)
                AppButton { primary: true; glyph: G.check; text: qsTr("Save"); key: "Ctrl+Enter"; onClicked: page.app.saveForm() }
            }
            Card {
            SectionHead { title: qsTr("The exam") }
            PlanForm { id: form; Layout.fillWidth: true }

            FormRow { label: qsTr("Length"); AppField { id: length; objectName: "examLength"; implicitWidth: Ui.px(80); placeholderText: "3h30" } AppText { Layout.fillWidth: true; text: qsTr("of the objective tests together; it paces the mock exams"); muted: true; small: true; wrapMode: Text.Wrap } }
            FormRow { label: qsTr("Wrong answer"); AppField { id: penalty; objectName: "examPenalty"; implicitWidth: Ui.px(80); placeholderText: "0" } AppText { Layout.fillWidth: true; text: qsTr("points taken off"); muted: true; small: true } }

            }
            Card {
            SectionHead { title: qsTr("Questions by subject") }
            AppText { Layout.fillWidth: true; text: qsTr("Questions × points for each one. The total sets how much of the plan the subject gets. With no number, the plan uses the one in grey, which is a guess."); muted: true; small: true; wrapMode: Text.Wrap }
            GridLayout {
                id: table
                Layout.fillWidth: true
                columns: Ui.wide ? 2 : 1
                columnSpacing: Ui.px(48)
                rowSpacing: Ui.px(8)
                uniformCellWidths: Ui.wide
                function reset() {
                    for (let i = 0; i < rows.count; ++i)
                        rows.itemAt(i).reset()
                }
                Repeater {
                    id: rows
                    model: backend.subjectRows
                    delegate: RowLayout {
                        id: line
                        required property var row
                        readonly property int count: Number(field.text) || 0
                        readonly property real points: page.read(worth.text)
                        readonly property real total: (count || row.guess || 0) * (points || 1)
                        function reset() {
                            field.text = row.questions || ""
                            worth.text = page.written(row.points)
                        }
                        Component.onCompleted: reset()
                        visible: !row.essayOnly
                        spacing: Ui.px(8)
                        Layout.fillWidth: true
                        AppText { text: line.row.name; Layout.fillWidth: true; wrapMode: Text.Wrap }
                        AppField { id: field; objectName: "questions" + line.row.subject; implicitWidth: Ui.px(52); placeholderText: line.row.guess || ""; validator: IntValidator { bottom: 0; top: 500 } Accessible.name: qsTr("Questions, %1").arg(line.row.name) }
                        AppText { text: "×"; muted: true }
                        AppField { id: worth; objectName: "points" + line.row.subject; implicitWidth: Ui.px(52); placeholderText: "1"; validator: RegularExpressionValidator { regularExpression: /[0-9]{0,3}([.,][0-9]{0,3})?/ } Accessible.name: qsTr("Points for each question, %1").arg(line.row.name) }
                        AppText { text: "= " + Number(line.total.toFixed(2)).toLocaleString(Qt.locale(), "g", 4); muted: true; Layout.preferredWidth: Ui.px(44) }
                    }
                }
            }

            }
            Card {
            SectionHead { title: qsTr("Essays") }
            AppText { Layout.fillWidth: true; text: essayList.count ? qsTr("They join the plan once 20% of the weight is in review. Remove them all if the exam has none.") : qsTr("This exam has no essay. Add one if it does, and it joins the plan."); muted: true; wrapMode: Text.Wrap }
            ListModel { id: essayList }
            Repeater {
                model: essayList
                delegate: RowLayout {
                    id: essay
                    required property int index
                    required property string name
                    required property string lines
                    required property string points
                    Layout.fillWidth: true
                    spacing: Ui.px(8)
                    AppField { objectName: "essayName" + essay.index; Layout.fillWidth: true; Layout.maximumWidth: Ui.px(300); text: essay.name; placeholderText: qsTr("Essay"); onTextEdited: essayList.setProperty(essay.index, "name", text) }
                    AppField { objectName: "essayLines" + essay.index; implicitWidth: Ui.px(60); text: essay.lines; placeholderText: "30"; validator: IntValidator { bottom: 0; top: 300 } Accessible.name: qsTr("Lines"); onTextEdited: essayList.setProperty(essay.index, "lines", text) }
                    AppText { text: qsTr("lines at most"); muted: true }
                    AppField { objectName: "essayPoints" + essay.index; implicitWidth: Ui.px(60); text: essay.points; placeholderText: "100"; validator: RegularExpressionValidator { regularExpression: /[0-9]{0,4}([.,][0-9]{0,2})?/ } Accessible.name: qsTr("Points"); onTextEdited: essayList.setProperty(essay.index, "points", text) }
                    AppText { text: qsTr("points"); muted: true }
                    AppButton { quiet: true; glyph: G.remove; Accessible.name: qsTr("Remove"); onClicked: essayList.remove(essay.index) }
                    Item { Layout.fillWidth: true }
                }
            }
            AppButton { objectName: "addEssay"; visible: essayList.count < 5; glyph: G.plus; text: qsTr("Add an essay"); onClicked: essayList.append({ part: 0, name: qsTr("Essay"), lines: "30", points: "100" }) }
            }
            Item { implicitHeight: Ui.px(10) }
        }
    }
}
