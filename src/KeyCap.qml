import QtQuick

// A key, said quietly: a tint behind it rather than a box around it.
Rectangle {
    id: cap
    property string key
    property color ink: roles.textMuted
    property color ground: Qt.alpha(roles.text, .1)
    implicitWidth: Math.max(label.implicitWidth + Ui.px(9), implicitHeight)
    implicitHeight: label.implicitHeight + Ui.px(2)
    color: ground
    radius: Math.max(Ui.corner, 2)
    AppText {
        id: label
        anchors.centerIn: parent
        text: cap.key
        color: cap.ink
        font.pixelSize: Math.max(10, Ui.small - 2)
    }
}
