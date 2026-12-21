import QtQuick

// The 0 to 5 you gave yourself.
Row {
    id: level
    property int value: 0
    spacing: Ui.px(3)
    Accessible.role: Accessible.StaticText
    Accessible.name: qsTr("Level %1 of 5").arg(value)
    Repeater {
        model: 5
        delegate: Rectangle {
            required property int index
            width: Ui.px(11)
            height: Ui.px(5)
            color: index < level.value ? roles.accent : roles.track
        }
    }
}
