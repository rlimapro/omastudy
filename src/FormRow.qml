import QtQuick
import QtQuick.Layouts

// A name on the left, its control on the right; one above the other when narrow.
GridLayout {
    id: form
    property string label
    property int labelWidth: Ui.px(112)
    default property alias control: slot.data
    Layout.fillWidth: true
    columns: Ui.narrow ? 1 : 2
    columnSpacing: Ui.px(14)
    rowSpacing: Ui.px(5)
    AppText {
        text: form.label
        font.weight: Font.Medium
        Layout.preferredWidth: Ui.narrow ? -1 : form.labelWidth
        Layout.alignment: Qt.AlignVCenter
        wrapMode: Text.Wrap
    }
    RowLayout {
        id: slot
        spacing: Ui.px(10)
        Layout.fillWidth: true
    }
}
