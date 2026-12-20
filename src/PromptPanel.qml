import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// A prompt of the user's own, pasted or typed.
Panel {
    id: panel
    property var app
    property int part: 0
    title: qsTr("My own prompt")
    subtitle: qsTr("Only the statement is needed. The aspects and their points come with the first marking.")
    multiline: true
    firstFocus: statement.area
    function openFor(test) {
        part = test
        name.text = ""
        statement.area.text = ""
        support.area.text = ""
        key.area.text = ""
        open()
    }
    onAccepted: {
        if (!statement.area.text.trim())
            return
        const prompt = essays.addPrompt(part, name.text, statement.area.text, support.area.text, key.area.text)
        if (prompt) {
            close()
            app.openEssay(prompt, 0)
        }
    }
    TextBox { id: statement; label: qsTr("Statement"); lines: 7 }
    FormRow { label: qsTr("Title"); AppField { id: name; Layout.fillWidth: true; placeholderText: qsTr("may be left blank") } }
    TextBox { id: support; label: qsTr("Supporting texts, if any"); lines: 3 }
    TextBox { id: key; label: qsTr("The examiners' model answer, if you have it"); lines: 3 }
    buttons: [AppButton { primary: true; text: qsTr("Write it"); key: "Ctrl+Enter"; onClicked: panel.accepted() }]
}
