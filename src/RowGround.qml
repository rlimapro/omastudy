import QtQuick

// What's behind a row of a list: the task under way, the cursor, the mouse.
Item {
    id: ground
    property bool current: false  // under way
    property bool cursor: false
    property bool lined: true
    property alias hovered: area.containsMouse
    signal clicked()
    signal doubleClicked()
    anchors.fill: parent

    Rectangle {
        anchors.fill: parent
        color: ground.current ? roles.current : area.containsMouse ? roles.card : "transparent"
        border.width: ground.cursor ? 2 : 0
        border.color: roles.text
        radius: ground.cursor ? Ui.corner : 0
    }
    Rectangle {
        visible: ground.current
        width: 3
        height: parent.height
        anchors.left: parent.left
        color: roles.accent
    }
    Rectangle {
        visible: ground.lined && !ground.cursor
        anchors.bottom: parent.bottom
        width: parent.width
        height: 1
        color: roles.border
    }
    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        onClicked: ground.clicked()
        onDoubleClicked: ground.doubleClicked()
    }
}
