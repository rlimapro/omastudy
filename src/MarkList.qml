import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// What was marked, noted or asked.
ColumnLayout {
    id: side
    property var app
    signal picked(var mark)
    spacing: Ui.px(8)
    AppText { text: qsTr("Marks"); font.bold: true }
    AppText { visible: list.count === 0; Layout.fillWidth: true; text: qsTr("Nothing marked yet."); muted: true; wrapMode: Text.Wrap }
    ListView {
        id: list
        objectName: "markList"
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        model: library.marks
        spacing: Ui.px(12)
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollMark {}
        delegate: Column {
            id: item
            required property var row
            width: ListView.view.width - Ui.px(10)
            spacing: Ui.px(3)
            AppText { width: parent.width; text: [item.row.kindName, item.row.place].filter(t => t).join(", "); muted: true; small: true }
            AppText { width: parent.width; visible: text !== ""; text: item.row.quote ? "“" + item.row.quote + "”" : ""; wrapMode: Text.Wrap; maximumLineCount: 4; elide: Text.ElideRight; TapHandler { onTapped: side.picked(item.row) } }
            AppText { width: parent.width; visible: text !== ""; text: item.row.body; muted: item.row.quote !== ""; wrapMode: Text.Wrap }
            Flow {
                width: parent.width
                spacing: Ui.px(14)
                AppButton { bare: true; text: qsTr("Go to it"); onClicked: side.picked(item.row) }
                AppButton { visible: item.row.kind !== "answer"; bare: true; text: item.row.body ? qsTr("Edit the note") : qsTr("Add a note"); onClicked: side.app.writeOn("mark", { id: item.row.id }, item.row.body) }
                AppButton { bare: true; text: qsTr("Delete"); onClicked: library.removeMark(item.row.id) }
            }
        }
    }
}
