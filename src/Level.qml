import QtQuick

// The 0 to 5 you gave yourself.
Row {
    id: level
    property int value: 0
    spacing: Ui.px(4)
    Accessible.role: Accessible.StaticText
    Accessible.name: qsTr("Level %1 of 5").arg(value)
    Repeater {
        model: 5
        delegate: Rectangle {
            required property int index
            width: Ui.px(14)
            height: Ui.px(8)
            color: index < level.value ? roles.accent : "transparent"
            border.color: index < level.value ? roles.accent : roles.control
        }
    }
}
