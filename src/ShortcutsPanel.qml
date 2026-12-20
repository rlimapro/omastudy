import QtQuick
import QtQuick.Layouts

Panel {
    id: panel
    property var here: []
    property var everywhere: []
    title: qsTr("Shortcuts")
    onAccepted: close()
    component Keys_: GridLayout {
        property alias keys: repeater.model
        columns: 1
        rowSpacing: Ui.px(7)
        Repeater {
            id: repeater
            delegate: RowLayout {
                id: line
                required property var modelData
                spacing: Ui.px(14)
                Item {
                    implicitWidth: Ui.px(110)
                    implicitHeight: cap.implicitHeight
                    KeyCap { id: cap; key: line.modelData.key }
                }
                AppText { text: line.modelData.text; Layout.fillWidth: true; wrapMode: Text.Wrap }
            }
        }
    }
    Keys_ { visible: panel.here.length > 0; keys: panel.here; Layout.fillWidth: true }
    Rectangle { visible: panel.here.length > 0; Layout.fillWidth: true; implicitHeight: 1; color: roles.border }
    Keys_ { keys: panel.everywhere; Layout.fillWidth: true }
}
