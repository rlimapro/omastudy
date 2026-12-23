import QtQuick
import QtQuick.Templates as T

T.CheckBox {
    id: box
    focusPolicy: Qt.TabFocus
    implicitWidth: contentItem.implicitWidth + leftPadding
    implicitHeight: Math.max(contentItem.implicitHeight, Ui.px(22))
    leftPadding: Ui.px(46)
    Accessible.name: text
    Keys.onReturnPressed: event => event.accepted = false

    // A switch, as settings are drawn on the web.
    indicator: Rectangle {
        width: Ui.px(34)
        height: Ui.px(20)
        x: box.mirrored ? box.width - width : 0
        anchors.verticalCenter: parent.verticalCenter
        radius: height / 2
        color: box.checked ? roles.accent : Qt.alpha(roles.text, .16)
        Behavior on color { ColorAnimation { duration: Ui.fast } }
        Rectangle {
            width: parent.height - Ui.px(4)
            height: width
            radius: width / 2
            y: Ui.px(2)
            x: box.checked ? parent.width - width - Ui.px(2) : Ui.px(2)
            color: box.checked ? roles.onAccent : roles.text
            Behavior on x { NumberAnimation { duration: Ui.fast; easing.type: Easing.OutCubic } }
        }
        Rectangle {
            visible: box.visualFocus
            anchors.fill: parent
            anchors.margins: -3
            color: "transparent"
            border.width: 2
            border.color: Qt.alpha(roles.accent, .7)
            radius: height / 2
        }
    }
    contentItem: AppText {
        text: box.text
        font.bold: box.font.bold
        verticalAlignment: Text.AlignVCenter
        wrapMode: Text.Wrap
    }
}
