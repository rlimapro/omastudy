import QtQuick
import QtQuick.Layouts

// A track or a lesson, new or not.
Panel {
    id: panel
    property string mode: "lesson"  // "track", "newTrack", "lesson" or "newLesson"
    property var row: ({})
    readonly property bool isTrack: mode === "track" || mode === "newTrack"
    readonly property bool isNew: mode === "newTrack" || mode === "newLesson"
    title: mode === "newTrack" ? qsTr("New track") : mode === "track" ? qsTr("Edit the track") : mode === "newLesson" ? qsTr("New lesson") : qsTr("Edit the lesson")
    firstFocus: name
    function openFor(what, values) {
        mode = what
        row = values
        name.text = values.name || ""
        link.text = values.url || ""
        done.checked = values.done || false
        on.checked = values.enabled !== false
        open()
    }
    onAccepted: {
        if (!name.text.trim())
            return
        const ok = mode === "newTrack" ? backend.addTrack(name.text)
                 : mode === "track" ? backend.editTrack(row.track, name.text, on.checked)
                 : mode === "newLesson" ? backend.addLesson(row.track, name.text, link.text)
                                        : backend.editLesson(row.topic, name.text, link.text, done.checked)
        if (!ok)
            return
        if (mode === "newLesson") {  // one after another
            name.text = ""
            link.text = ""
            name.forceActiveFocus()
        } else {
            close()
        }
    }
    FormRow { label: qsTr("Name"); AppField { id: name; objectName: "lessonName"; Layout.fillWidth: true } }
    FormRow { visible: !panel.isTrack; label: qsTr("Link"); AppField { id: link; Layout.fillWidth: true; placeholderText: qsTr("of the video or the text; may be left blank") } }
    AppCheck { id: done; visible: panel.mode === "lesson"; Layout.fillWidth: true; text: qsTr("Lesson finished") }
    AppCheck { id: on; visible: panel.mode === "track"; Layout.fillWidth: true; text: qsTr("In the plan of each week") }
    buttons: [AppButton { primary: true; text: panel.isNew ? qsTr("Add") : qsTr("Save"); key: "Enter"; onClicked: panel.accepted() }]
}
