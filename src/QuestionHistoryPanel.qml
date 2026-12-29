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

    // Three totals: all, from reviews, from question sessions.
    GridLayout {
        Layout.fillWidth: true
        columns: 5
        columnSpacing: Ui.px(18)
        rowSpacing: Ui.px(6)
        AppText { text: ""; Layout.fillWidth: true }
        AppText { text: qsTr("answered"); muted: true; font.pixelSize: Ui.caption; Layout.alignment: Qt.AlignRight }
        AppText { text: qsTr("right, in all"); muted: true; font.pixelSize: Ui.caption; Layout.alignment: Qt.AlignRight }
        AppText { text: qsTr("wrong, in all"); muted: true; font.pixelSize: Ui.caption; Layout.alignment: Qt.AlignRight }
        HelpTip { body: qsTr("All the questions of this topic, then those logged in reviews and those of the rest: question focuses, extra practice and mock exams. New leaves out the ones redone from the mistakes notebook: it is the number your question bank shows; its right and wrong need \"wrong again\" filled in each time you log redone ones. Below, every logging, the latest first; the line under each is the total up to then. If your question bank keeps one running notebook, log only what it shows now minus the last total here.") }
        Repeater {
            model: (panel.history.totals || []).length * 5
            delegate: AppText {
                required property int index
                readonly property var total: panel.history.totals[Math.floor(index / 5)]
                readonly property int column: index % 5
                readonly property bool first: Math.floor(index / 5) === 0
                Layout.alignment: column === 0 ? Qt.AlignLeft : Qt.AlignRight
                text: column === 0 ? total.name : column === 1 ? total.done : column === 2 ? total.right : column === 3 ? total.wrong : ""
                font.weight: first || total.key ? Font.Bold : column === 0 ? Font.Normal : Font.DemiBold
                font.pixelSize: first && column > 0 ? Ui.base + 3 : Ui.base
                font.features: { "tnum": 1 }
                color: column === 3 && total.wrong > 0 ? roles.danger : column === 0 && !first && !total.key ? roles.textMuted : roles.text
            }
        }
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
                AppText { width: parent.width; text: line.modelData.total + (line.modelData.split ? " · " + line.modelData.split : ""); muted: true; small: true; elide: Text.ElideRight }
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
