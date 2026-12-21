import QtQuick
import QtQuick.Layouts

// The last look before the plan exists: what the document may not say.
Panel {
    id: panel
    property var app
    property bool focusIt: true
    readonly property string goalName: backend.comeback.goalName || backend.plan.name || ""
    title: qsTr("Create the plan")
    subtitle: [importer.view.subjects, importer.view.topics].join(", ")
    firstFocus: form.first
    onAboutToShow: { focusIt = true; form.load(importer.view) }
    onAccepted: {
        form.asked = true
        if (form.valid && importer.create(Object.assign({ focus: focusIt }, form.values))) {
            close()
            // Its topics come in the order of the document, which isn't one to learn in.
            if (focusIt && notebook.busy === "")
                notebook.suggestOrder(0)
            app.go(focusIt ? "syllabus" : "today")
        }
    }
    AppText { Layout.fillWidth: true; visible: text !== ""; text: importer.view.examPast || ""; color: roles.warning; wrapMode: Text.Wrap }
    PlanForm { id: form; Layout.fillWidth: true }
    FormRow {
        visible: backend.hasPlan
        label: qsTr("Focus")
        Choice {
            objectName: "importFocus"
            Layout.fillWidth: true
            label: qsTr("Focus")
            options: [{ value: true, text: qsTr("On this one, from now") }, { value: false, text: qsTr("Only keep it for later") }]
            value: panel.focusIt
            onPicked: v => panel.focusIt = v
        }
    }
    AppText {
        Layout.fillWidth: true
        visible: backend.hasPlan
        text: !panel.focusIt ? qsTr("Your days stay as they are. Activate it in Plans (P) when you want.")
              : backend.settings.keepGoal ? qsTr("“%1” is still your final goal: its reviews go on where the day has room, and after this exam the app offers to come back to it.").arg(goalName)
                                          : qsTr("“%1” is still your final goal: it waits, and after this exam the app offers to come back to it.").arg(goalName)
        muted: true
        small: true
        wrapMode: Text.Wrap
    }
    buttons: [AppButton { primary: true; text: qsTr("Create the plan"); key: "Enter"; onClicked: panel.accepted() }]
}
