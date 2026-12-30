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

    // The page scrolls when the window is short, so the sessions always have
    // room, above the dock of actions.
    Flickable {
        id: scroll
        anchors.fill: parent
        anchors.margins: Ui.margin
        anchors.bottomMargin: 0
        anchors.rightMargin: Ui.margin - gutter  // the scroll bar stays out of the column
        readonly property int gutter: Ui.px(12)
        contentHeight: column.height
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        ScrollBar.vertical: ScrollMark {}
    ColumnLayout {
        id: column
        width: scroll.width - scroll.gutter
        height: Math.max(scroll.height, implicitHeight)
        spacing: Ui.px(18)

        PageHead {
            eyebrow: page.view.subject || ""
            title: page.view.name || ""
            subtitle: [page.view.status, page.view.questions, page.view.reviewed].filter(t => t).join(", ")
            GuessMark { kind: backend.syllabus && backend.outsideOf(page.view.subject || "") }
            AppButton { glyph: G.clock; text: qsTr("Questions history"); key: "H"; onClicked: page.app.openQuestionHistory(page.topic) }
            AppButton { glyph: G.notebook; text: qsTr("Notebook of this topic"); key: "B"; onClicked: page.app.openNotes(page.topic) }
        }
        Card {
            padding: Ui.px(20)
            spacing: Ui.px(14)
        RowLayout {
            Layout.fillWidth: true
            spacing: Ui.px(16)
            ColumnLayout {
                Layout.fillWidth: true
                spacing: Ui.px(2)
                AppText { text: qsTr("Level"); font.weight: Font.DemiBold }
                AppText { Layout.fillWidth: true; text: (page.view.ownLevel || false) ? qsTr("Set for this topic") : qsTr("Follows the subject's"); muted: true; small: true }
            }
        Flow {
            spacing: Ui.px(12)
            LevelStepper { value: page.view.level || 0; onChanged: by => backend.changeTopicLevel(page.topic, by) }
            AppButton { visible: page.view.ownLevel || false; text: qsTr("Use the subject's level"); onClicked: backend.inheritLevel(page.topic) }
            AppText { visible: !(page.view.ownLevel || false); text: qsTr("the subject's"); muted: true; small: true; height: Ui.px(32); verticalAlignment: Text.AlignVCenter }
        }
        }
        AppText {
            Layout.fillWidth: true
            visible: text !== ""
            text: [page.view.ahead || "", (page.view.needs || []).length ? qsTr("Depends on") + ": " + page.view.needs.map(n => n.name).join(", ") : ""].filter(t => t).join("\n")
            wrapMode: Text.Wrap
            muted: true
            small: true
        }
        }
        TopicNote { topic: page.topic; Layout.fillWidth: true }
        TopicBank { topic: page.topic; Layout.fillWidth: true }
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: Ui.px(260)
            Layout.bottomMargin: Ui.px(96)  // clear of the dock
            radius: Ui.radius
            color: Ui.raised
            border.width: 1
            border.color: Ui.line
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: Ui.px(8)
            anchors.topMargin: Ui.px(16)
            spacing: Ui.px(8)
        SectionHead { title: qsTr("Sessions"); detail: qsTr("%1% estimated mastery").arg(page.view.mastery || 0); Layout.leftMargin: Ui.inset; Layout.rightMargin: Ui.inset }
        AppText { visible: list.count === 0; Layout.leftMargin: Ui.inset; text: qsTr("Not studied yet."); muted: true }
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
                width: ListView.view.width
                height: Ui.px(38)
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
    }
    }
}
