import QtQuick
import QtQuick.Layouts

Item {
    id: meter
    property string name
    property string detail
    property real share: 0
    property bool drawn: true
    property color ink: roles.accent
    Layout.fillWidth: true
    implicitHeight: label.implicitHeight + Ui.px(14)
    AppText { id: label; anchors.left: parent.left; width: parent.width - figure.width - Ui.px(12); text: meter.name; small: true }
    AppText { id: figure; anchors.right: parent.right; anchors.baseline: label.baseline; text: meter.detail; muted: true; small: true }
    Rectangle {
        visible: meter.drawn
        anchors.bottom: parent.bottom
        width: parent.width
        height: Ui.px(6)
        radius: height / 2
        color: Qt.alpha(roles.text, .08)
        Rectangle {
            width: Math.max(parent.height, parent.width * Math.max(0, Math.min(1, meter.share)))
            visible: meter.share > 0
            height: parent.height
            radius: height / 2
            color: meter.ink
            Behavior on width { NumberAnimation { duration: Ui.calm; easing.type: Easing.OutCubic } }
        }
    }
}
