import QtQuick
import QtQuick.Layouts

// Questions done after the day's focuses: pick the topic, then log them.
// The topics studied today come first; typing looks through the whole plan.
Panel {
    id: panel
    property var app
    property var today: []
    property var all: []
    property int at: 0
    readonly property bool searching: field.text.trim() !== ""
    readonly property var found: {
        if (!searching)
            return today
        const plain = t => t.normalize("NFD").replace(/[\u0300-\u036f]/g, "").toLowerCase()
        const wanted = plain(field.text.trim())
        return all.filter(t => plain(t.name + " " + t.subject).includes(wanted)).slice(0, 8)
    }
    title: qsTr("Log questions")
    subtitle: qsTr("Questions done outside the focuses. They count toward your hours and the mistakes notebook, not the cycle.")
    firstFocus: field
    onAboutToShow: { today = backend.studiedToday(); all = backend.otherTopics(0); field.text = ""; at = 0 }
    onAccepted: if (found[at]) { const topic = found[at].topic; close(); app.logExtra(topic) }
    Shortcut { sequence: "Down"; enabled: panel.opened; onActivated: panel.at = Math.min(panel.found.length - 1, panel.at + 1) }
    Shortcut { sequence: "Up"; enabled: panel.opened; onActivated: panel.at = Math.max(0, panel.at - 1) }

    AppField { id: field; objectName: "extraSearch"; Layout.fillWidth: true; placeholderText: qsTr("Find another topic by name or subject"); onTextChanged: panel.at = 0 }
    RowLayout {
        visible: !panel.searching && panel.today.length > 0
        Layout.fillWidth: true
        Layout.topMargin: Ui.px(6)
        spacing: Ui.px(10)
        AppText { text: qsTr("Studied today").toUpperCase(); muted: true; small: true; font.weight: Font.DemiBold; font.letterSpacing: 1 }
        Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Ui.line }
    }
    AppText {
        visible: panel.found.length === 0
        Layout.fillWidth: true
        text: panel.searching ? qsTr("Nothing with “%1”.").arg(field.text) : qsTr("Nothing studied today yet. Find the topic above.")
        muted: true
        wrapMode: Text.Wrap
    }
    ColumnLayout {
        Layout.fillWidth: true
        spacing: Ui.px(2)
        Repeater {
            model: panel.found
            delegate: Item {
                id: line
                required property var modelData
                required property int index
                Layout.fillWidth: true
                implicitHeight: Ui.px(44)
                RowGround { cursor: line.index === panel.at; onClicked: { panel.at = line.index; panel.accepted() } }
                Rectangle {
                    id: dot
                    anchors.left: parent.left
                    anchors.leftMargin: Ui.px(10)
                    anchors.verticalCenter: parent.verticalCenter
                    width: Ui.px(28); height: width; radius: width / 2
                    color: Qt.alpha(roles.kindQuestions, line.index === panel.at ? .28 : .16)
                    Icon { anchors.centerIn: parent; glyph: G.target; color: roles.kindQuestions; size: Ui.base }
                }
                Column {
                    anchors.left: dot.right
                    anchors.leftMargin: Ui.px(12)
                    anchors.right: chevron.left
                    anchors.rightMargin: Ui.px(8)
                    anchors.verticalCenter: parent.verticalCenter
                    AppText { width: parent.width; text: line.modelData.name; elide: Text.ElideRight }
                    AppText { width: parent.width; text: line.modelData.subject; muted: true; small: true; elide: Text.ElideRight }
                }
                Icon {
                    id: chevron
                    anchors.right: parent.right
                    anchors.rightMargin: Ui.px(10)
                    anchors.verticalCenter: parent.verticalCenter
                    glyph: G.chevronRight
                    color: roles.textMuted
                    opacity: line.index === panel.at ? 1 : .4
                    size: Ui.base
                }
            }
        }
    }
}
