import QtQuick
import QtQuick.Layouts

// A card that a list fills: the list scrolls inside its rounded edges.
Rectangle {
    id: pane
    property int padding: Ui.px(8)
    default property alias inside: column.data
    Layout.fillWidth: true
    Layout.fillHeight: true
    radius: Ui.radius
    color: Ui.raised
    border.width: 1
    border.color: Ui.line
    clip: true
    ColumnLayout {
        id: column
        anchors.fill: parent
        anchors.margins: pane.padding
        spacing: 0
    }
}
