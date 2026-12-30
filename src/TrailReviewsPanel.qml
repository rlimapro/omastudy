import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// The reviews of a day ahead: which topic of which subject. A topic opens
// its page.
Panel {
    id: panel
    property var app
    property var reviews: []
    title: qsTr("%Ln reviews", "", reviews.length)
    function openFor(row) {
        reviews = row.reviews || []
        subtitle = row.dayTitle || ""
        open()
    }
    buttons: [AppButton { primary: true; text: qsTr("Close"); key: "Enter"; onClicked: panel.close() }]

    AppText {
        Layout.fillWidth: true
        Layout.preferredWidth: Ui.px(440)
        text: qsTr("Planned by how soon each would be forgotten; the day itself may still move them.")
        muted: true
        small: true
        wrapMode: Text.Wrap
    }
    ListView {
        Layout.fillWidth: true
        Layout.preferredHeight: Math.min(contentHeight, Ui.px(360))
        clip: true
        model: panel.reviews
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollMark {}
        delegate: Item {
            id: line
            required property var modelData
            width: ListView.view.width
            height: Ui.px(48)
            RowGround { onClicked: { panel.close(); panel.app.openTopic(line.modelData.topic) } }
            Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Ui.line }
            Column {
                anchors.left: parent.left
                anchors.leftMargin: Ui.px(8)
                anchors.right: parent.right
                anchors.rightMargin: Ui.px(8)
                anchors.verticalCenter: parent.verticalCenter
                spacing: Ui.px(2)
                AppText { width: parent.width; text: line.modelData.name; elide: Text.ElideRight }
                AppText { width: parent.width; text: line.modelData.subject + (line.modelData.kept ? " · " + qsTr("kept from another plan") : ""); muted: true; small: true; elide: Text.ElideRight }
            }
        }
    }
}
