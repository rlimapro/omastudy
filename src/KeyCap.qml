import QtQuick

Rectangle {
    id: cap
    property string key
    property color ink: roles.textMuted
    property color line: roles.control
    implicitWidth: Math.max(label.implicitWidth + Ui.px(10), implicitHeight)
    implicitHeight: label.implicitHeight + Ui.px(2)
    color: "transparent"
    border.color: cap.line
    radius: Ui.corner
    AppText {
        id: label
        anchors.centerIn: parent
        text: cap.key
        color: cap.ink
        font.pixelSize: Math.max(10, Ui.small - 1)
    }
}
