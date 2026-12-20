import QtQuick
import QtQuick.Layouts

Panel {
    id: panel
    property var app
    property var all: []
    property int at: 0
    property bool notes: false  // to the topic's notebook, rather than its page
    readonly property var found: {
        const plain = t => t.normalize("NFD").replace(/[\u0300-\u036f]/g, "").toLowerCase()
        const wanted = plain(field.text.trim())
        return all.filter(t => plain(t.name + " " + t.subject).includes(wanted)).slice(0, 8)
    }
    title: qsTr("Find a topic")
    firstFocus: field
    onAboutToShow: { all = backend.otherTopics(0); field.text = ""; at = 0 }
    onAccepted: if (found[at]) { close(); notes ? app.openNotes(found[at].topic) : app.openTopic(found[at].topic) }
    Shortcut { sequence: "Down"; enabled: panel.opened; onActivated: panel.at = Math.min(panel.found.length - 1, panel.at + 1) }
    Shortcut { sequence: "Up"; enabled: panel.opened; onActivated: panel.at = Math.max(0, panel.at - 1) }

    AppField { id: field; objectName: "search"; Layout.fillWidth: true; placeholderText: qsTr("Part of its name, or the subject"); onTextChanged: panel.at = 0 }
    AppText { visible: panel.found.length === 0; text: qsTr("Nothing with “%1”.").arg(field.text); muted: true }
    ColumnLayout {
        Layout.fillWidth: true
        spacing: 0
        Repeater {
            model: panel.found
            delegate: Item {
                id: line
                required property var modelData
                required property int index
                Layout.fillWidth: true
                implicitHeight: Ui.px(32)
                RowGround { cursor: line.index === panel.at; onClicked: { panel.at = line.index; panel.accepted() } }
                AppText { anchors.left: parent.left; anchors.leftMargin: Ui.px(8); anchors.verticalCenter: parent.verticalCenter; width: parent.width - subject.width - Ui.px(26); text: line.modelData.name }
                AppText { id: subject; anchors.right: parent.right; anchors.rightMargin: Ui.px(8); anchors.verticalCenter: parent.verticalCenter; width: Math.min(implicitWidth, line.width * .45); text: line.modelData.subject; muted: true; small: true }
            }
        }
    }
}
