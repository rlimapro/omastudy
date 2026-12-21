import QtQuick

// What's behind a row of a list: the task under way, the cursor, the mouse. A
// tint, not a frame, so that a list reads as words and not as boxes.
Item {
    id: ground
    property bool current: false  // under way
    property bool cursor: false
    property bool lined: false
    property alias hovered: area.containsMouse
    signal clicked()
    signal doubleClicked()
    anchors.fill: parent

    Rectangle {
        anchors.fill: parent
        color: ground.current ? roles.current : ground.cursor ? roles.card : area.containsMouse ? Qt.alpha(roles.card, .5) : "transparent"
        radius: Ui.corner
    }
    Rectangle {
        visible: ground.current || ground.cursor
        width: Ui.px(2)
        height: parent.height
        anchors.left: parent.left
        color: ground.cursor ? roles.text : roles.accent
    }
    Rectangle {
        visible: ground.lined && !ground.cursor && !ground.current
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
