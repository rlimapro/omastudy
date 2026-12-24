import QtQuick
import QtQuick.Layouts

// The last look before the plan exists: what the document may not say.
Panel {
    id: panel
    property var app
    title: qsTr("Create the plan")
    subtitle: [importer.view.subjects, importer.view.topics].join(", ")
    firstFocus: form.first
    onAboutToShow: form.load(importer.view)
    // The plan made from the notice is the one studied from now on; another
    // can be picked again in Plans.
    onAccepted: {
        form.asked = true
        if (form.valid && importer.create(Object.assign({ focus: true }, form.values))) {
            close()
            app.go("syllabus")
        }
    }
    PlanForm { id: form; Layout.fillWidth: true }
    buttons: [AppButton { primary: true; text: qsTr("Create the plan"); key: "Enter"; onClicked: panel.accepted() }]
}
