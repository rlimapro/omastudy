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
        spacing: Ui.px(16)

        ColumnLayout {
            Layout.fillWidth: true
            spacing: Ui.px(3)
            AppText { text: page.view.name || ""; font.pixelSize: Ui.title; font.bold: true; Layout.fillWidth: true; wrapMode: Text.Wrap }
            AppText {
                Layout.fillWidth: true
                text: [page.view.subject, page.view.status, page.view.questions].filter(t => t).join(", ")
                muted: true
                wrapMode: Text.Wrap
            }
        }
        AppText { Layout.fillWidth: true; text: page.view.ahead || ""; wrapMode: Text.Wrap }
        Flow {
            Layout.fillWidth: true
            spacing: Ui.px(16)
            LevelStepper { value: page.view.level || 0; onChanged: by => backend.changeTopicLevel(page.topic, by) }
            AppButton { visible: page.view.ownLevel || false; text: qsTr("Use the subject's level"); onClicked: backend.inheritLevel(page.topic) }
            AppText { visible: !(page.view.ownLevel || false); text: qsTr("the subject's"); muted: true; small: true; height: Ui.px(30); verticalAlignment: Text.AlignVCenter }
        }
        Flow {
            visible: (page.view.needs || []).length > 0
            Layout.fillWidth: true
            spacing: Ui.px(10)
            AppText { text: qsTr("Depends on"); muted: true }
            Repeater {
                model: page.view.needs || []
                delegate: AppText { required property var modelData; text: modelData.name }
            }
        }
        Flow {
            Layout.fillWidth: true
            spacing: Ui.px(10)
            AppButton { text: qsTr("Study material"); key: "L"; onClicked: page.app.openMaterial(page.topic) }
            AppButton { text: qsTr("Notebook of this topic"); key: "B"; onClicked: page.app.openNotes(page.topic) }
        }
        RowLayout {
            Layout.fillWidth: true
            AppText { text: qsTr("Sessions"); font.bold: true; Layout.fillWidth: true }
            AppText { text: qsTr("%1% estimated mastery").arg(page.view.mastery || 0); muted: true; small: true }
        }
        AppText { visible: list.count === 0; text: qsTr("Not studied yet."); muted: true }
        ListView {
            id: list
            objectName: "sessionList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: page.view.sessions || []
            boundsBehavior: Flickable.StopAtBounds
            highlightMoveDuration: 0
            ScrollBar.vertical: ScrollMark {}
            delegate: Item {
                id: line
                required property var modelData
                required property int index
                width: ListView.view.width - Ui.px(8)  // room for the scroll bar
                height: Ui.px(33)
                RowGround {
                    cursor: line.ListView.isCurrentItem
                    onClicked: list.currentIndex = line.index
                    onDoubleClicked: page.app.enter()
                }
                AppText { anchors.left: parent.left; anchors.leftMargin: Ui.px(9); anchors.verticalCenter: parent.verticalCenter; text: line.modelData.date; muted: true; small: true }
                KindMark { anchors.left: parent.left; anchors.leftMargin: Ui.px(80); anchors.verticalCenter: parent.verticalCenter; kind: line.modelData.kind; name: line.modelData.kindName; named: true }
                AppText { anchors.left: parent.left; anchors.leftMargin: Ui.px(190); anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; text: line.modelData.text }
            }
        }
    }
}
