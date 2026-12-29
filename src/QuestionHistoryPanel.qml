import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Every logging of questions of a topic, newest first, with the totals up to
// each: so what a question bank's notebook shows now, less what it showed at
// the last logging, is what to log.
Panel {
    id: panel
    property int topic: 0
    property var history: ({})
    readonly property var rows: history.rows || []
    title: qsTr("Questions of this topic")
    subtitle: backend.topicView(topic).name || ""
    function openFor(id) {
        topic = id
        history = backend.topicQuestionHistory(id)
        open()
    }
    buttons: [AppButton { primary: true; text: qsTr("Close"); key: "Enter"; onClicked: panel.close() }]

    RowLayout {
        Layout.fillWidth: true
        spacing: Ui.px(24)
        Repeater {
            model: [[panel.history.done || 0, qsTr("answered"), roles.text], [panel.history.right || 0, qsTr("right, in all"), roles.text], [panel.history.wrong || 0, qsTr("wrong, in all"), roles.danger]]
            delegate: ColumnLayout {
                required property var modelData
                spacing: Ui.px(2)
                AppText { text: parent.modelData[0]; font.family: Ui.displayFamily; font.pixelSize: Ui.title; font.weight: Font.Bold; color: parent.modelData[2] }
                AppText { text: parent.modelData[1]; muted: true; font.pixelSize: Ui.caption }
            }
        }
        Item { Layout.fillWidth: true }
        HelpTip { body: qsTr("Every time questions of this topic were logged, the latest first; the line under each is the total up to then. If your question bank keeps one running notebook, log only what it shows now minus the last total here.") }
    }
    AppText { visible: panel.rows.length === 0; text: qsTr("No questions logged for this topic yet."); muted: true }
    ListView {
        id: list
        visible: panel.rows.length > 0
        Layout.fillWidth: true
        Layout.preferredWidth: Ui.px(460)
        Layout.preferredHeight: Math.min(contentHeight, Ui.px(360))
        clip: true
        model: panel.rows
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollMark {}
        delegate: Item {
            id: line
            required property var modelData
            width: ListView.view.width
            height: Ui.px(54)
            Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Ui.line }
            Column {
                anchors.left: parent.left
                anchors.right: counts.left
                anchors.rightMargin: Ui.px(12)
                anchors.verticalCenter: parent.verticalCenter
                spacing: Ui.px(3)
                Row {
                    spacing: Ui.px(10)
                    AppText { text: line.modelData.when; small: true; font.weight: Font.DemiBold; anchors.verticalCenter: parent.verticalCenter }
                    KindMark { kind: line.modelData.kind; name: line.modelData.kindName; named: true; anchors.verticalCenter: parent.verticalCenter }
                }
                AppText { width: parent.width; text: line.modelData.total; muted: true; small: true; elide: Text.ElideRight }
            }
            Row {
                id: counts
                anchors.right: parent.right
                anchors.rightMargin: Ui.px(6)
                anchors.verticalCenter: parent.verticalCenter
                spacing: Ui.px(12)
                AppText { text: qsTr("%1 right").arg(line.modelData.right); font.weight: Font.DemiBold; font.features: { "tnum": 1 } }
                AppText { text: qsTr("%1 wrong").arg(line.modelData.wrong); color: line.modelData.wrong > 0 ? roles.danger : roles.textMuted; font.weight: Font.DemiBold; font.features: { "tnum": 1 } }
                AppText { visible: line.modelData.blank > 0; text: qsTr("%1 blank").arg(line.modelData.blank); muted: true; small: true }
            }
        }
    }
}
