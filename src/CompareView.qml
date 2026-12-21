import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Two exams side by side: three numbers, and the topics behind them. What is
// put inside it goes between the two.
ColumnLayout {
    id: view
    property var info: ({})
    default property alias extra: middle.data
    signal toggled(int link)
    spacing: Ui.px(14)

    function move(by) { list.currentIndex = Math.max(0, Math.min(list.count - 1, list.currentIndex + by)) }
    function toggle() {
        const row = (info.rows || [])[list.currentIndex]
        if (row && row.row === "pair")
            toggled(row.link)
    }
    onInfoChanged: {
        // The rows are new, but the place is the same.
        const at = list.currentIndex, y = list.contentY
        list.model = info.rows || []
        list.currentIndex = Math.min(list.count - 1, Math.max(1, at))  // past the first heading
        list.contentY = Math.max(0, Math.min(y, list.contentHeight - list.height))
    }

    component Figure: ColumnLayout {
        id: figure
        property string number
        property string text
        spacing: 0
        Layout.maximumWidth: Ui.px(230)
        AppText { text: figure.number; font.pixelSize: Math.round(Ui.base * 2) }
        AppText { Layout.fillWidth: true; text: figure.text; muted: true; wrapMode: Text.Wrap }
    }
    AppText { Layout.fillWidth: true; text: qsTr("%1 beside %2").arg(view.info.other || "").arg(view.info.mine || ""); font.pixelSize: Ui.title; font.bold: true; wrapMode: Text.Wrap }
    Flow {
        Layout.fillWidth: true
        spacing: Ui.px(36)
        Figure { number: view.info.shared || 0; text: qsTr("topics in both, %1 already studied").arg(view.info.studied || 0) }
        Figure { number: view.info.fresh || 0; text: qsTr("only in %1").arg(view.info.other || "") + (view.info.known ? ", " + qsTr("%1 already studied").arg(view.info.known) : "") }
        Figure { number: view.info.left || 0; text: qsTr("only in %1").arg(view.info.mine || "") }
    }
    ColumnLayout { id: middle; Layout.fillWidth: true; Layout.fillHeight: false; spacing: Ui.px(10) }
    ListView {
        id: list
        objectName: "compareList"
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        highlightMoveDuration: 0
        ScrollBar.vertical: ScrollMark {}
        delegate: Item {
            id: item
            required property var modelData
            required property int index
            readonly property bool head: modelData.row === "group"
            readonly property bool pair: modelData.row === "pair"
            width: ListView.view.width - Ui.px(8)
            height: Ui.px(head ? 42 : 30)
            Accessible.role: head ? Accessible.Heading : pair ? Accessible.CheckBox : Accessible.ListItem
            Accessible.name: modelData.name + ", " + modelData.detail
            Accessible.checked: pair && modelData.on
            RowGround { cursor: item.ListView.isCurrentItem; onClicked: list.currentIndex = item.index; onDoubleClicked: view.toggle() }
            Rectangle {
                id: box
                visible: item.pair
                x: Ui.px(9)
                anchors.bottom: parent.bottom
                anchors.bottomMargin: Ui.px(9)
                width: Ui.px(13)
                height: width
                color: item.pair && item.modelData.on ? roles.accent : "transparent"
                border.color: item.pair && item.modelData.on ? roles.accent : roles.control
                TapHandler { onTapped: { list.currentIndex = item.index; view.toggle() } }
            }
            AppText {
                anchors.left: parent.left
                anchors.leftMargin: Ui.px(item.head ? 9 : item.pair ? 34 : 24)
                anchors.right: detail.left
                anchors.rightMargin: Ui.px(10)
                anchors.bottom: parent.bottom
                anchors.bottomMargin: Ui.px(7)
                text: item.modelData.name
                font.bold: item.head
                color: item.pair && !item.modelData.on ? roles.textMuted : roles.text
            }
            AppText {
                id: detail
                anchors.right: parent.right
                anchors.rightMargin: Ui.px(9)
                anchors.bottom: parent.bottom
                anchors.bottomMargin: Ui.px(7)
                width: Math.min(implicitWidth, item.width * .45)
                text: item.modelData.detail
                color: item.modelData.studied ? roles.accent : roles.textMuted
                small: true
            }
        }
    }
}
