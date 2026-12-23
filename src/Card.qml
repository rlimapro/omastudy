import QtQuick
import QtQuick.Layouts

// The surface everything sits on: a soft rounded card that lifts a little off
// the page. Children go in a column with the card's padding.
Rectangle {
    id: card
    property int padding: Ui.px(22)
    property bool hoverable: false
    property bool accented: false
    readonly property alias hovered: area.containsMouse
    default property alias content: column.data
    property alias spacing: column.spacing
    signal clicked()
    Layout.fillWidth: true
    implicitWidth: column.implicitWidth + padding * 2
    implicitHeight: column.implicitHeight + padding * 2
    radius: Ui.radius
    color: accented ? Qt.tint(Ui.raised, Qt.alpha(roles.accent, .08)) : hoverable && area.containsMouse ? Qt.tint(Ui.raised, Ui.hover) : Ui.raised
    border.width: 1
    border.color: accented ? Qt.alpha(roles.accent, .35) : Ui.line
    Behavior on color { ColorAnimation { duration: Ui.fast } }
    MouseArea {
        id: area
        anchors.fill: parent
        enabled: card.hoverable
        hoverEnabled: card.hoverable
        cursorShape: card.hoverable ? Qt.PointingHandCursor : Qt.ArrowCursor
        onClicked: card.clicked()
    }
    ColumnLayout {
        id: column
        x: card.padding
        y: card.padding
        width: card.width - card.padding * 2
        spacing: Ui.px(14)
    }
}
