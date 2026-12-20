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
    onAccepted: {
        form.asked = true
        if (form.valid && importer.create(form.values)) {
            close()
            app.go("syllabus")
        }
    }
    AppText { Layout.fillWidth: true; visible: text !== ""; text: importer.view.examPast || ""; color: roles.warning; wrapMode: Text.Wrap }
    PlanForm { id: form; Layout.fillWidth: true }
    AppText { Layout.fillWidth: true; visible: backend.hasPlan; text: qsTr("It becomes the active one. The others keep their progress, and what you know of a topic serves them all."); muted: true; small: true; wrapMode: Text.Wrap }
    buttons: [AppButton { primary: true; text: qsTr("Create the plan"); key: "Enter"; onClicked: panel.accepted() }]
}
