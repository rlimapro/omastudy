import QtQuick
import QtQuick.Layouts

// What to ask Claude for a topic, and whether the mistakes go along.
Panel {
    id: panel
    property string what: "summary"
    readonly property int mistakes: notebook.current.sending || 0
    title: qsTr("Ask Claude")
    subtitle: notebook.current.name || ""
    firstFocus: choice
    onAboutToShow: { what = notebook.current.hasSummary && !notebook.current.fresh ? "flashcards" : "summary"; along.checked = true }
    onAccepted: { close(); notebook.generate(notebook.current.topic, what, along.checked) }
    Choice {
        id: choice
        Layout.fillWidth: true
        label: panel.title
        options: [{ value: "summary", text: qsTr("Summary") }, { value: "flashcards", text: qsTr("Cards") }]
        value: panel.what
        onPicked: v => panel.what = v
    }
    AppCheck { id: along; visible: panel.mistakes > 0; Layout.fillWidth: true; text: qsTr("Start from my mistakes: sends %Ln questions, with your reasoning", "", panel.mistakes) }
    AppText { visible: panel.mistakes === 0; Layout.fillWidth: true; text: qsTr("There are no mistakes kept for this topic, so it will be about the topic as a whole."); muted: true; wrapMode: Text.Wrap }
    AppText { visible: panel.what === "summary" && (notebook.current.hasSummary || false); Layout.fillWidth: true; text: qsTr("The new summary takes the place of the one there is."); muted: true; wrapMode: Text.Wrap }
    AppText { Layout.fillWidth: true; text: qsTr("The name of the topic and what is chosen here go to Claude, through your own plan, and use part of its limit. The result comes without a source, so check what matters."); muted: true; small: true; wrapMode: Text.Wrap }
    buttons: [AppButton { primary: true; text: qsTr("Send"); key: "Enter"; onClicked: panel.accepted() }]
}
