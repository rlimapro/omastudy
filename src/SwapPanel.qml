import QtQuick
import QtQuick.Layouts

Panel {
    id: panel
    property int task: 0
    property var options: []
    property int at: 0
    title: qsTr("Study something else now")
    subtitle: qsTr("The task you leave comes first on your next day.")
    function openFor(id) {
        options = backend.swapOptions(id)
        task = id
        at = 0
        open()
    }
    enterAccepts: options.length > 0
    onAccepted: { close(); backend.swap(task, options[at].turn) }
    Shortcut { sequence: "Down"; enabled: panel.opened; onActivated: panel.at = Math.min(panel.options.length - 1, panel.at + 1) }
    Shortcut { sequence: "Up"; enabled: panel.opened; onActivated: panel.at = Math.max(0, panel.at - 1) }

    AppText { visible: panel.options.length === 0; Layout.fillWidth: true; text: qsTr("No other subject is waiting in the cycle."); muted: true; wrapMode: Text.Wrap }
    ColumnLayout {
        Layout.fillWidth: true
        spacing: 0
        Repeater {
            model: panel.options
            delegate: Item {
                id: line
                required property var modelData
                required property int index
                Layout.fillWidth: true
                implicitHeight: Ui.px(48)
                RowGround { cursor: line.index === panel.at; onClicked: panel.at = line.index; onDoubleClicked: panel.accepted() }
                KindMark { anchors.left: parent.left; anchors.leftMargin: Ui.px(10); anchors.verticalCenter: parent.verticalCenter; kind: line.modelData.kind }
                Column {
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.left: parent.left
                    anchors.leftMargin: Ui.px(34)
                    anchors.right: squares.left
                    anchors.rightMargin: Ui.px(10)
                    AppText { width: parent.width; text: line.modelData.title }
                    AppText { width: parent.width; text: line.modelData.subject + ". " + line.modelData.kindName; muted: true; small: true }
                }
                FocusSquares { id: squares; anchors.right: parent.right; anchors.rightMargin: Ui.px(10); anchors.verticalCenter: parent.verticalCenter; total: line.modelData.focuses }
            }
        }
    }
    buttons: [AppButton { visible: panel.options.length > 0; primary: true; text: qsTr("Swap"); key: "Enter"; onClicked: panel.accepted() }]
}
