import QtQuick
import QtQuick.Layouts

// The same head on every page: what it is, one line about it, and at the far
// side what there is to do.
GridLayout {
    id: head
    property string title
    property string subtitle
    default property alias actions: slot.data
    readonly property bool acting: slot.implicitWidth > 0
    Layout.fillWidth: true
    columns: Ui.narrow ? 1 : 2
    columnSpacing: Ui.px(24)
    rowSpacing: Ui.px(12)
    ColumnLayout {
        Layout.fillWidth: true
        Layout.alignment: Qt.AlignTop
        spacing: Ui.px(5)
        AppText { Layout.fillWidth: true; text: head.title; font.pixelSize: Ui.title; font.bold: true; wrapMode: Text.Wrap }
        AppText { Layout.fillWidth: true; visible: text !== ""; text: head.subtitle; muted: true; wrapMode: Text.Wrap }
    }
    Row {
        id: slot
        visible: head.acting
        Layout.alignment: Qt.AlignTop
        spacing: Ui.px(8)
    }
}
