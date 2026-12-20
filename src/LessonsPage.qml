import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Foundation tracks: short lessons that run beside the cycle.
Item {
    id: page
    property var app
    property var sets: []
    readonly property var row: list.count && list.currentIndex >= 0 && list.currentIndex < backend.lessonRows.count && backend.lessonRows.revision >= 0 ? backend.lessonRows.at(list.currentIndex) : null

    function load() { sets = backend.lessonSets() }
    function move(by) { if (list.count) list.currentIndex = Math.max(0, Math.min(list.count - 1, list.currentIndex + by)) }
    function enter() { if (row) app.editLesson(row.row === "track" ? "track" : "lesson", row) }
    function add() { row ? app.editLesson("newLesson", { track: row.track }) : app.editLesson("newTrack", {}) }
    function remove() { if (row) backend.removeLesson(row) }
    function shift(by) {
        if (!row || row.row !== "lesson")
            return
        const key = row.key
        backend.moveLesson(row.topic, by)
        list.currentIndex = backend.lessonRows.indexOf(key)
    }
    function watch() { if (row && row.url) Qt.openUrlExternally(row.url) }
    Connections {
        target: backend
        function onChanged() {
            page.load()
            if (list.count)
                list.currentIndex = Math.max(0, Math.min(list.count - 1, list.currentIndex))
        }
    }

    ColumnLayout {
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.topMargin: Ui.margin
        width: Math.min(parent.width - 2 * Ui.margin, Ui.px(760))
        spacing: 0
        AppText { Layout.fillWidth: true; text: qsTr("Foundation"); font.pixelSize: Ui.title; font.bold: true }
        AppText {
            Layout.fillWidth: true
            Layout.topMargin: Ui.px(3)
            text: qsTr("Lessons on the basics, a few each week beside the cycle. A topic of the syllabus can wait for one: edit it and fill in “Depends on”.")
            muted: true
            wrapMode: Text.Wrap
        }
        Flow {
            visible: page.sets.length > 0
            Layout.fillWidth: true
            Layout.topMargin: Ui.px(14)
            spacing: Ui.px(10)
            Repeater {
                model: page.sets
                delegate: AppButton {
                    required property var modelData
                    primary: list.count === 0
                    text: qsTr("Add %1, %2").arg(modelData.name).arg(modelData.count)
                    onClicked: backend.addLessonSet(modelData.code)
                }
            }
        }
        ListView {
            id: list
            objectName: "lessonList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.topMargin: Ui.px(14)
            clip: true
            model: backend.lessonRows
            boundsBehavior: Flickable.StopAtBounds
            highlightMoveDuration: 0
            ScrollBar.vertical: ScrollMark {}
            delegate: Item {
                id: item
                required property var row
                required property int index
                readonly property bool head: row.row === "track"
                width: ListView.view.width - Ui.px(8)  // room for the scroll bar
                height: Ui.px(head ? 42 : 30)
                Accessible.role: Accessible.ListItem
                Accessible.name: row.name + ", " + row.detail
                RowGround { cursor: item.ListView.isCurrentItem; onClicked: list.currentIndex = item.index; onDoubleClicked: page.enter() }
                AppText {
                    anchors.left: parent.left
                    anchors.leftMargin: Ui.px(item.head ? 9 : 24)
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: Ui.px(7)
                    width: parent.width - detail.width - Ui.px(item.head ? 28 : 43)
                    text: item.row.name
                    font.bold: item.head
                    muted: item.row.done
                }
                AppText {
                    id: detail
                    anchors.right: parent.right
                    anchors.rightMargin: Ui.px(9)
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: Ui.px(7)
                    text: [item.row.detail, item.row.url ? qsTr("link") : ""].filter(t => t).join(", ")
                    muted: true
                    small: true
                }
            }
        }
    }
}
