import QtQuick
import QtQuick.Layouts

Panel {
    id: panel
    property var app
    title: qsTr("New plan")
    firstFocus: form.first
    onAboutToShow: form.load({})
    onAccepted: {
        form.asked = true
        if (form.valid && backend.createPlan(form.values.name, form.values.options, form.values.start, form.values.exam, form.values.notice) > 0 && (backend.setBoard(form.values.board), true)) {
            close()
            app.go("syllabus")
        }
    }
    PlanForm { id: form; Layout.fillWidth: true }
    buttons: [AppButton { primary: true; text: qsTr("Create the plan"); key: "Enter"; onClicked: panel.accepted() },
              AppButton { text: qsTr("Import a PDF"); onClicked: { panel.close(); panel.app.push("import") } }]
}
