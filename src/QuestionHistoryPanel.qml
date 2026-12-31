import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// The questions of a topic in two kinds: the new ones, which compare with a
// question bank, and the mistakes notebook's, redone in reviews. Then every
// logging, the latest first, with what it had of each.
Panel {
    id: panel
    property int topic: 0
    property var history: ({})
    readonly property var rows: history.rows || []
    readonly property var totals: history.totals || []
    readonly property var fresh: totals[0] || ({})
    readonly property var notebook: totals[1] || ({})
    readonly property var all: totals[2] || ({})
    title: qsTr("Questions of this topic")
    subtitle: backend.topicView(topic).name || ""
    function openFor(id) {
        topic = id
        history = backend.topicQuestionHistory(id)
        open()
    }
    function percent(share) { return share >= 0 ? Math.round(100 * share) + "%" : "" }
    buttons: [AppButton { primary: true; text: qsTr("Close"); key: "Enter"; onClicked: panel.close() }]

    // One of the two totals: how many, how right, and a bar of it.
    component Total: Rectangle {
        id: box
        property var total: ({})
        property string label
        property string hint
        property color ink: roles.accent
        Layout.fillWidth: true
        Layout.preferredWidth: 1
        implicitHeight: inside.implicitHeight + Ui.px(28)
        radius: Ui.radius
        color: Qt.tint(Ui.raised, Qt.alpha(box.ink, .06))
        border.width: 1
        border.color: Qt.alpha(box.ink, .25)
        ColumnLayout {
            id: inside
            anchors.fill: parent
            anchors.margins: Ui.px(14)
            spacing: Ui.px(6)
            RowLayout {
                spacing: Ui.px(8)
                Rectangle { implicitWidth: Ui.px(8); implicitHeight: Ui.px(8); radius: Ui.px(4); color: box.ink }
                AppText { text: box.label; small: true; font.weight: Font.DemiBold }
                Item { Layout.fillWidth: true }
                AppText { text: panel.percent(box.total.share ?? -1); small: true; muted: true; font.features: { "tnum": 1 } }
            }
            AppText { text: box.total.done || 0; font.family: Ui.displayFamily; font.pixelSize: Ui.display; font.weight: Font.Bold; font.letterSpacing: -1; font.features: { "tnum": 1 } }
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: Ui.px(5)
                radius: height / 2
                color: Qt.alpha(roles.text, .08)
                Rectangle {
                    visible: (box.total.share ?? -1) > 0
                    width: parent.width * Math.max(0, box.total.share ?? 0)
                    height: parent.height
                    radius: height / 2
                    color: box.ink
                }
            }
            AppText {
                Layout.fillWidth: true
                text: (box.total.done || 0) === 0 ? qsTr("None yet")
                      : box.total.right === undefined || box.total.right === null ? qsTr("Right and wrong unknown: fill in “wrong again”")
                      : qsTr("%1 right · %2 wrong").arg(box.total.right).arg(box.total.wrong)
                muted: true
                small: true
                wrapMode: Text.Wrap
            }
            AppText { Layout.fillWidth: true; visible: box.hint !== ""; text: box.hint; muted: true; font.pixelSize: Ui.caption; wrapMode: Text.Wrap }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.preferredWidth: Ui.px(500)
        spacing: Ui.px(12)
        Total { objectName: "newTotal"; total: panel.fresh; label: qsTr("New questions"); hint: qsTr("Compare with your question bank"); ink: roles.kindQuestions }
        Total { objectName: "notebookTotal"; total: panel.notebook; label: qsTr("Mistakes notebook"); hint: qsTr("Redone in reviews"); ink: roles.kindReview }
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: Ui.px(6)
        AppText {
            Layout.fillWidth: true
            text: (panel.all.done || 0) > 0 ? qsTr("In all, %Ln questions, %1 right.", "", panel.all.done).arg(panel.percent(panel.all.share)) : ""
            muted: true
            small: true
        }
        HelpTip { body: qsTr("New questions: from question days, extra questions, mock exams and what a review had time for. They are the number your question bank shows. Mistakes notebook: the ones redone from it, in reviews. Below, every logging, the latest first.") }
    }

    AppText { visible: panel.rows.length === 0; text: qsTr("No questions logged for this topic yet."); muted: true }
    ListView {
        id: list
        visible: panel.rows.length > 0
        Layout.fillWidth: true
        Layout.topMargin: Ui.px(4)
        Layout.preferredHeight: Math.min(contentHeight, Ui.px(300))
        clip: true
        spacing: Ui.px(6)
        model: panel.rows
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollMark {}
        delegate: Rectangle {
            id: line
            required property var modelData
            readonly property bool hasNew: modelData.newDone > 0
            readonly property bool hasRedone: modelData.redone > 0
            width: ListView.view.width - Ui.px(8)
            height: Ui.px(56)
            radius: Math.min(Ui.px(8), Ui.radius)
            color: Qt.alpha(roles.text, .035)
            ColumnLayout {
                anchors.left: parent.left
                anchors.leftMargin: Ui.px(12)
                anchors.verticalCenter: parent.verticalCenter
                spacing: Ui.px(4)
                AppText { text: line.modelData.when; small: true; font.weight: Font.DemiBold; font.features: { "tnum": 1 } }
                KindMark { kind: line.modelData.kind; name: line.modelData.kindName; named: true; muted: true }
            }
            // What it had: new ones and the notebook's, each with its right and wrong.
            Row {
                anchors.right: parent.right
                anchors.rightMargin: Ui.px(12)
                anchors.verticalCenter: parent.verticalCenter
                spacing: Ui.px(18)
                Repeater {
                    model: [
                        { shown: line.hasNew, count: qsTr("%Ln new", "", line.modelData.newDone), right: line.modelData.newRight, wrong: line.modelData.newWrong, ink: roles.kindQuestions },
                        { shown: line.hasRedone, count: qsTr("%Ln redone", "", line.modelData.redone), right: line.hasRedone && line.modelData.redoneWrong !== undefined && line.modelData.redoneWrong !== null ? line.modelData.redone - line.modelData.redoneWrong : null, wrong: line.modelData.redoneWrong, ink: roles.kindReview }
                    ]
                    delegate: Column {
                        id: part
                        required property var modelData
                        visible: modelData.shown
                        spacing: Ui.px(2)
                        Row {
                            anchors.right: parent.right
                            spacing: Ui.px(6)
                            Rectangle { anchors.verticalCenter: parent.verticalCenter; width: Ui.px(6); height: width; radius: width / 2; color: part.modelData.ink }
                            AppText { text: part.modelData.count; small: true; font.weight: Font.DemiBold; font.features: { "tnum": 1 } }
                        }
                        AppText {
                            anchors.right: parent.right
                            readonly property var one: part.modelData
                            text: one.right === null || one.right === undefined ? qsTr("right and wrong unknown") : qsTr("%1 right · %2 wrong").arg(one.right).arg(one.wrong)
                            color: roles.textMuted
                            font.pixelSize: Ui.caption
                            font.features: { "tnum": 1 }
                        }
                    }
                }
            }
        }
    }
}
