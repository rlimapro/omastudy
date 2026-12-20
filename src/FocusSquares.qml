import QtQuick

// Up to four focuses as squares, more as a count.
Item {
    id: squares
    property int total: 0
    property real done: 0  // fractions fill a square part way
    property bool active: false
    implicitWidth: total > 4 ? label.implicitWidth : row.implicitWidth
    implicitHeight: Ui.px(12)
    visible: total > 0
    Accessible.role: Accessible.StaticText
    Accessible.name: label.text

    Row {
        id: row
        visible: squares.total <= 4
        spacing: Ui.px(5)
        Repeater {
            model: Math.min(4, squares.total)
            delegate: Rectangle {
                id: square
                required property int index
                readonly property real fill: Math.max(0, Math.min(1, squares.done - index))
                width: Ui.px(12)
                height: Ui.px(12)
                color: "transparent"
                border.color: fill > 0 ? roles.accent : roles.control
                Rectangle {
                    width: Math.round(parent.width * square.fill)
                    height: parent.height
                    color: roles.accent
                }
            }
        }
    }
    AppText {
        id: label
        visible: squares.total > 4
        anchors.verticalCenter: parent.verticalCenter
        text: qsTr("%1 of %2 focuses").arg(Math.floor(squares.done)).arg(squares.total)
        small: true
        muted: true
    }
}
