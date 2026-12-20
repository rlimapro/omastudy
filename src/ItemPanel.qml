import QtQuick
import QtQuick.Layouts

// A subject or a topic, new or not.
Panel {
    id: panel
    property string mode: "topic"   // "subject", "topic", "editSubject", "editTopic",
                                    // or "importTopic", "importNewTopic", "importSubject" of a draft
    property int target: 0          // the subject it goes to, or what is edited
    property string size: "normal"
    property var needs: []          // [{ topic, name }]
    property var others: []
    readonly property bool isSubject: mode === "subject" || mode === "editSubject" || mode === "importSubject"
    readonly property bool isNew: mode === "subject" || mode === "topic" || mode === "importNewTopic"
    property string original
    readonly property var twin: opened && mode === "topic" && name.text.trim() ? backend.conflict(target, name.text) : ({})
    readonly property var matches: {
        const wanted = find.text.trim().toLowerCase()
        return wanted ? others.filter(o => o.name.toLowerCase().includes(wanted) && !needs.some(n => n.topic === o.topic)).slice(0, 4) : []
    }
    title: isNew ? (isSubject ? qsTr("New subject") : qsTr("New topic")) : isSubject ? qsTr("Edit the subject") : qsTr("Edit the topic")
    firstFocus: name

    function openFor(what, id, values) {
        mode = what
        target = id
        original = values.name || ""
        name.text = values.name || ""
        size = values.size || "normal"
        needs = values.needs || []
        questions.text = values.questions || ""
        others = what === "editTopic" ? backend.otherTopics(id) : []
        find.text = ""
        same.checked = false
        open()
        name.selectAll()
    }
    onAccepted: {
        if (find.activeFocus && matches.length) {
            needs = needs.concat([matches[0]])
            find.text = ""
            return
        }
        const text = name.text
        if (!text.trim())
            return
        if (mode.startsWith("import")) {
            if (mode === "importSubject")
                importer.editSubject(target, text, Number(questions.text) || 0)
            else if (mode === "importTopic")
                importer.editTopic(target, original, text, size)
            else
                importer.addTopic(target, text, size)
            return close()
        }
        const ok = mode === "subject" ? backend.addSubject(text)
                 : mode === "topic" ? backend.addItem(target, text, size, same.checked)
                 : mode === "editSubject" ? backend.editSubject(target, text, Number(questions.text) || 0)
                                          : backend.editTopic(target, text, size, needs.map(n => n.topic))
        if (!ok)
            return
        // One after another, without opening it again.
        if (mode === "topic") {
            name.text = ""
            same.checked = false
            name.forceActiveFocus()
        } else {
            close()
        }
    }

    FormRow { label: qsTr("Name"); labelWidth: Ui.px(100); AppField { id: name; objectName: "itemName"; Layout.fillWidth: true } }
    AppCheck { id: same; visible: panel.twin.name !== undefined; Layout.fillWidth: true; text: qsTr("It is the same topic already in %1, studied once for both").arg(panel.twin.subject || "") }
    FormRow {
        visible: panel.isSubject && !panel.isNew
        label: qsTr("Questions")
        labelWidth: Ui.px(100)
        AppField { id: questions; implicitWidth: Ui.px(70); validator: IntValidator { bottom: 0; top: 500 } }
        AppText { text: qsTr("in the exam; blank if unknown"); muted: true; small: true; Layout.fillWidth: true; wrapMode: Text.Wrap }
    }
    FormRow {
        visible: !panel.isSubject
        label: qsTr("Size")
        labelWidth: Ui.px(100)
        Choice {
            Layout.fillWidth: true
            label: qsTr("Size")
            options: [{ value: "short", text: qsTr("Short") }, { value: "normal", text: qsTr("Normal") }, { value: "long", text: qsTr("Long") }]
            value: panel.size
            onPicked: v => panel.size = v
        }
    }
    FormRow {
        visible: panel.mode === "editTopic"
        label: qsTr("Depends on")
        labelWidth: Ui.px(100)
        ColumnLayout {
            Layout.fillWidth: true
            spacing: Ui.px(6)
            Repeater {
                model: panel.needs
                delegate: RowLayout {
                    id: needed
                    required property var modelData
                    Layout.fillWidth: true
                    AppText { text: needed.modelData.name; Layout.fillWidth: true }
                    AppButton { bare: true; text: qsTr("Remove"); onClicked: panel.needs = panel.needs.filter(n => n.topic !== needed.modelData.topic) }
                }
            }
            AppField { id: find; Layout.fillWidth: true; placeholderText: qsTr("Type to find a topic") }
            Repeater {
                model: panel.matches
                delegate: AppButton {
                    required property var modelData
                    bare: true
                    text: modelData.name + ", " + modelData.subject
                    onClicked: { panel.needs = panel.needs.concat([modelData]); find.text = "" }
                }
            }
        }
    }
    buttons: [AppButton { primary: true; text: panel.mode === "topic" || panel.mode === "importNewTopic" ? qsTr("Add") : qsTr("Save"); key: "Enter"; onClicked: panel.accepted() }]
}
