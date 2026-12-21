import QtQuick
import QtQuick.Layouts

// A name, a figure, and how much of the whole it is, as a line under both.
Item {
    id: meter
    property string name
    property string detail
    property real share: 0
    property bool drawn: true
    property color ink: roles.accent
    Layout.fillWidth: true
    implicitHeight: label.implicitHeight + Ui.px(8)
    AppText { id: label; anchors.left: parent.left; width: parent.width - figure.width - Ui.px(12); text: meter.name }
    AppText { id: figure; anchors.right: parent.right; anchors.baseline: label.baseline; text: meter.detail; muted: true; small: true }
    Rectangle {
        visible: meter.drawn
        anchors.bottom: parent.bottom
        width: parent.width
        height: Ui.px(3)
        color: roles.track
        Rectangle { width: parent.width * Math.max(0, Math.min(1, meter.share)); height: parent.height; color: meter.ink }
    }
}
