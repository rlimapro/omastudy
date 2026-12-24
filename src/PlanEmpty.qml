import QtQuick
import QtQuick.Layouts

// What an empty list says: an icon in a soft circle, a title and a line.
ColumnLayout {
    id: empty
    property string glyph: G.info
    property string title
    property string text
    default property alias actions: slot.data
    spacing: Ui.px(8)
    Rectangle {
        Layout.alignment: Qt.AlignHCenter
        Layout.bottomMargin: Ui.px(4)
        implicitWidth: Ui.px(52)
        implicitHeight: Ui.px(52)
        radius: width / 2
        color: Qt.alpha(roles.accent, .12)
        Icon { anchors.centerIn: parent; glyph: empty.glyph; color: roles.accent; size: Ui.heading + 4 }
    }
    AppText { Layout.fillWidth: true; visible: text !== ""; horizontalAlignment: Text.AlignHCenter; text: empty.title; font.weight: Font.DemiBold; font.pixelSize: Ui.base + 1; wrapMode: Text.Wrap }
    AppText { Layout.fillWidth: true; visible: text !== ""; horizontalAlignment: Text.AlignHCenter; text: empty.text; muted: true; small: true; wrapMode: Text.Wrap }
    Row { id: slot; Layout.alignment: Qt.AlignHCenter; Layout.topMargin: Ui.px(6); spacing: Ui.px(8); visible: children.length > 0 }
}
