import QtQuick

// Two of the plans there are, side by side.
Item {
    id: page
    property var app
    property alias info: view.info
    function move(by) { view.move(by) }
    CompareView { id: view; anchors.fill: parent; anchors.margins: Ui.margin; anchors.bottomMargin: 0 }
}
