import QtQuick
import QtQuick.Layouts

Panel {
    id: panel
    property var app
    property var view: ({})
    readonly property bool startable: view.planned === true
    property int material: 0
    title: view.title || ""
    subtitle: view.subject || ""
    firstFocus: startable ? startButton : topicButton
    enterAccepts: startable && !backend.timer.active
    function openFor(task, turn) {
        view = backend.taskDetail(task, turn)
        material = task ? shelf.linkFor(task) : 0
        if (view.kind)
            open()
    }
    onAccepted: { close(); backend.startTask(view.task) }

    KindMark { pill: true; kind: panel.view.kind || ""; name: panel.view.kindName || ""; named: true }
    AppText { Layout.fillWidth: true; text: panel.view.reason || ""; wrapMode: Text.Wrap }
    FormRow { label: qsTr("When"); AppText { text: panel.view.when || "" } }
    FormRow { label: qsTr("Length"); AppText { text: panel.view.length || "" } }
    FormRow { visible: view.topic > 0; label: qsTr("Topic"); AppText { Layout.fillWidth: true; text: [panel.view.status, panel.view.mastery].filter(t => t).join(", "); wrapMode: Text.Wrap } }
    AppText { visible: panel.startable && backend.timer.active; text: qsTr("Finish the current task first."); muted: true; small: true }

    buttons: [
        AppButton { id: startButton; visible: panel.startable; enabled: !backend.timer.active; primary: true; glyph: G.play; text: qsTr("Start"); key: "Enter"; onClicked: panel.accepted() },
        AppButton { id: topicButton; visible: panel.view.topic > 0; glyph: G.syllabus; text: qsTr("Open the topic"); onClicked: { panel.close(); panel.app.openTopic(panel.view.topic) } },
        AppButton { visible: panel.view.topic > 0 && panel.material > 0; glyph: G.pdf; text: qsTr("Open the material"); onClicked: { panel.close(); shelf.open(panel.material) } },
        AppButton { visible: (panel.view.url || "") !== ""; glyph: G.open; text: qsTr("Open the link"); onClicked: Qt.openUrlExternally(panel.view.url) }
    ]
}
