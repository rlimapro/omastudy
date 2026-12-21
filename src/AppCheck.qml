import QtQuick
import QtQuick.Templates as T

T.CheckBox {
    id: box
    focusPolicy: Qt.TabFocus
    implicitWidth: contentItem.implicitWidth + leftPadding
    implicitHeight: Math.max(contentItem.implicitHeight, Ui.px(22))
    leftPadding: Ui.px(24)
    Accessible.name: text
    Keys.onReturnPressed: event => event.accepted = false

    indicator: Rectangle {
        width: Ui.px(14)
        height: width
        x: box.mirrored ? box.width - width : 0
        anchors.verticalCenter: parent.verticalCenter
        color: box.checked ? roles.accent : "transparent"
        border.width: box.checked ? 0 : 1
        border.color: roles.control
        radius: Ui.corner
        AppText {
            anchors.centerIn: parent
            visible: box.checked
            text: "✓"
            color: roles.onAccent
            font.bold: true
            small: true
        }
        Rectangle {
            visible: box.visualFocus
            anchors.fill: parent
            anchors.margins: -4
            color: "transparent"
            border.width: 2
            border.color: roles.text
            radius: Ui.corner
        }
    }
    contentItem: AppText {
        text: box.text
        font.bold: box.font.bold
        verticalAlignment: Text.AlignVCenter
        wrapMode: Text.Wrap
    }
}
