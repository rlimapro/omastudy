import QtQuick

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
        color: ground.current ? Qt.alpha(roles.accent, .12) : ground.cursor ? Qt.alpha(roles.text, .07) : area.containsMouse ? Ui.hover : "transparent"
        radius: Ui.corner
        border.width: ground.current ? 1 : 0
        border.color: Qt.alpha(roles.accent, .3)
        Behavior on color { ColorAnimation { duration: Ui.fast } }
    }
    Rectangle {
        visible: ground.lined && !ground.cursor && !ground.current && !area.containsMouse
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: Ui.px(10)
        anchors.rightMargin: Ui.px(10)
        height: 1
        color: Ui.line
    }
    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: ground.clicked()
        onDoubleClicked: ground.doubleClicked()
    }
}
