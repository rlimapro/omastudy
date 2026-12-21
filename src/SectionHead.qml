import QtQuick
import QtQuick.Layouts

// The name of a part of a page, with its figure at the far side.
Item {
    id: head
    property string title
    property string detail
    Layout.fillWidth: true
    implicitWidth: name.implicitWidth + Ui.px(12) + aside.implicitWidth
    implicitHeight: name.implicitHeight
    AppText { id: name; anchors.left: parent.left; width: Math.min(implicitWidth, parent.width); text: head.title; font.bold: true }
    AppText {
        id: aside
        anchors.right: parent.right
        anchors.baseline: name.baseline
        width: Math.max(0, Math.min(implicitWidth, parent.width - name.width - Ui.px(12)))
        text: head.detail
        muted: true
        small: true
    }
}
