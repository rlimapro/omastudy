import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Item {
    id: page
    property var app
    property bool dated: false

    function load() {
        form.load(backend.plan)
        table.reset()
    }
    function save() {
        form.asked = true
        if (!form.valid)
            return false
        const dates = form.values.start !== backend.plan.start || form.values.exam !== backend.plan.exam
        if (!backend.updatePlan(form.values))
            return false
        for (let i = 0; i < rows.count; ++i) {
            const line = rows.itemAt(i)
            if (line.count !== line.row.questions)
                backend.editSubject(line.row.subject, line.row.name, line.count)
        }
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
        contentHeight: column.implicitHeight + Ui.margin
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        ScrollBar.vertical: ScrollMark {}

        ColumnLayout {
            id: column
            width: Math.min(scroll.width, Ui.px(620))
            spacing: Ui.px(16)
            AppText { text: qsTr("Plan settings"); font.pixelSize: Ui.title; font.bold: true }
            PlanForm { id: form; Layout.fillWidth: true }

            AppText { Layout.topMargin: Ui.px(10); text: qsTr("Questions by subject"); font.bold: true }
            AppText { Layout.fillWidth: true; text: qsTr("How many questions the exam has of each one sets its weight. Blank means unknown: it gets the average."); muted: true; wrapMode: Text.Wrap }
            ColumnLayout {
                id: table
                Layout.fillWidth: true
                spacing: Ui.px(6)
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
                        function reset() { field.text = row.questions || "" }
                        Component.onCompleted: reset()
                        Layout.fillWidth: true
                        AppText { text: line.row.name; Layout.fillWidth: true }
                        AppField { id: field; implicitWidth: Ui.px(70); validator: IntValidator { bottom: 0; top: 500 } Accessible.name: line.row.name }
                    }
                }
            }
            AppButton { Layout.topMargin: Ui.px(8); primary: true; text: qsTr("Save"); key: "Ctrl+Enter"; onClicked: page.app.saveForm() }
        }
    }
}
