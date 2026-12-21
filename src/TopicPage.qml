import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Item {
    id: page
    property var app
    property int topic: 0
    property var view: ({})
    readonly property var session: view.sessions && list.currentIndex >= 0 ? view.sessions[list.currentIndex] : null

    function show(id) {
        topic = id
        refresh()
        list.currentIndex = 0
    }
    function refresh() {
        if (topic)
            view = backend.topicView(topic)
        if (topic && view.name === undefined) {  // undone, or removed
            topic = 0
            app.leave("topic")
        }
    }
    function move(by) { list.currentIndex = Math.max(0, Math.min(list.count - 1, list.currentIndex + by)) }
    Connections { target: backend; function onChanged() { page.refresh() } }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Ui.margin
        anchors.bottomMargin: 0
        spacing: Ui.px(24)

        PageHead {
            title: page.view.name || ""
            subtitle: [page.view.subject, page.view.status, page.view.questions].filter(t => t).join(", ")
            AppButton { text: qsTr("Notebook of this topic"); key: "B"; onClicked: page.app.openNotes(page.topic) }
        }
        Flow {
            Layout.fillWidth: true
            spacing: Ui.px(16)
            LevelStepper { value: page.view.level || 0; onChanged: by => backend.changeTopicLevel(page.topic, by) }
            AppButton { visible: page.view.ownLevel || false; text: qsTr("Use the subject's level"); onClicked: backend.inheritLevel(page.topic) }
            AppText { visible: !(page.view.ownLevel || false); text: qsTr("the subject's"); muted: true; small: true; height: Ui.px(32); verticalAlignment: Text.AlignVCenter }
        }
        AppText {
            Layout.fillWidth: true
            visible: text !== ""
            text: [page.view.ahead || "", (page.view.needs || []).length ? qsTr("Depends on") + ": " + page.view.needs.map(n => n.name).join(", ") : ""].filter(t => t).join("\n")
            wrapMode: Text.Wrap
        }
        SectionHead { title: qsTr("Sessions"); detail: qsTr("%1% estimated mastery").arg(page.view.mastery || 0); Layout.topMargin: Ui.px(4); Layout.bottomMargin: -Ui.px(12) }
        AppText { visible: list.count === 0; Layout.topMargin: Ui.px(4); text: qsTr("Not studied yet."); muted: true }
        ListView {
            id: list
            objectName: "sessionList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: -Ui.inset
            Layout.rightMargin: -Ui.inset
            clip: true
            model: page.view.sessions || []
            boundsBehavior: Flickable.StopAtBounds
            highlightMoveDuration: 0
            ScrollBar.vertical: ScrollMark {}
            delegate: Item {
                id: line
                required property var modelData
                required property int index
                width: ListView.view.width
                height: Ui.px(33)
                RowGround {
                    cursor: line.ListView.isCurrentItem
                    onClicked: list.currentIndex = line.index
                    onDoubleClicked: page.app.enter()
                }
                AppText { anchors.left: parent.left; anchors.leftMargin: Ui.inset; anchors.verticalCenter: parent.verticalCenter; text: line.modelData.date; muted: true; small: true }
                KindMark { anchors.left: parent.left; anchors.leftMargin: Ui.px(84); anchors.verticalCenter: parent.verticalCenter; kind: line.modelData.kind; name: line.modelData.kindName; named: true }
                AppText { anchors.left: parent.left; anchors.leftMargin: Ui.px(190); anchors.rightMargin: Ui.inset; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; text: line.modelData.text }
            }
        }
    }
}
