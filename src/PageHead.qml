import QtQuick
import QtQuick.Layouts

GridLayout {
    id: head
    property string title
    property string subtitle
    property string eyebrow      // a small line over the title
    default property alias actions: slot.data
    readonly property bool acting: slot.implicitWidth > 0
    Layout.fillWidth: true
    Layout.bottomMargin: Ui.px(6)
    columns: Ui.narrow ? 1 : 2
    columnSpacing: Ui.px(24)
    rowSpacing: Ui.px(14)
    ColumnLayout {
        Layout.fillWidth: true
        Layout.alignment: Qt.AlignTop
        spacing: Ui.px(6)
        AppText {
            Layout.fillWidth: true
            visible: text !== ""
            text: head.eyebrow.toUpperCase()
            color: roles.accent
            font.pixelSize: Ui.caption
            font.weight: Font.DemiBold
            font.letterSpacing: Ui.px(1.2)
        }
        AppText {
            Layout.fillWidth: true
            text: head.title
            font.family: Ui.displayFamily
            font.pixelSize: Ui.title
            font.weight: Font.DemiBold
            font.letterSpacing: -0.4
            wrapMode: Text.Wrap
        }
        AppText { Layout.fillWidth: true; visible: text !== ""; text: head.subtitle; muted: true; wrapMode: Text.Wrap }
    }
    Row {
        id: slot
        visible: head.acting
        Layout.alignment: Qt.AlignTop | Qt.AlignRight
        spacing: Ui.px(8)
    }
}
