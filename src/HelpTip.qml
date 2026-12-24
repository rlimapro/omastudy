import QtQuick
import QtQuick.Templates as T

// A small "?" that keeps an explanation off the screen until it is wanted:
// hovered or clicked, a card beside it says what the thing next to it means.
T.AbstractButton {
    id: tip
    property string title
    property string body
    property int side: Qt.AlignBottom   // where the card opens: below, or to the right
    implicitWidth: Ui.px(16)
    implicitHeight: Ui.px(16)
    hoverEnabled: true
    focusPolicy: Qt.NoFocus
    Accessible.name: title || qsTr("What is this?")
    Accessible.description: body

    background: Rectangle {
        radius: width / 2
        color: tip.hovered || card.visible ? Qt.alpha(roles.accent, .18) : "transparent"
        border.width: 1
        border.color: tip.hovered || card.visible ? Qt.alpha(roles.accent, .6) : Qt.alpha(roles.text, .28)
        Behavior on color { ColorAnimation { duration: Ui.fast } }
    }
    contentItem: AppText {
        text: "?"
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        font.pixelSize: Ui.caption - 2
        font.weight: Font.Bold
        color: tip.hovered || card.visible ? roles.accent : roles.textMuted
    }
    property bool pinned: false
    onClicked: { pinned = !pinned; pinned ? card.open() : card.close() }
    onHoveredChanged: hovered ? card.open() : linger.restart()
    Timer { id: linger; interval: 200; onTriggered: if (!tip.pinned && !tip.hovered && !cardHover.hovered) card.close() }

    T.Popup {
        id: card
        readonly property real room: Ui.px(300)
        x: tip.side === Qt.AlignRight ? tip.width + Ui.px(8) : Math.round(tip.width / 2 - width / 2)
        y: tip.side === Qt.AlignRight ? Math.round(tip.height / 2 - height / 2) : tip.height + Ui.px(8)
        width: Math.min(room, column.implicitWidth + leftPadding + rightPadding)
        implicitHeight: column.implicitHeight + topPadding + bottomPadding
        padding: Ui.px(14)
        margins: Ui.px(8)
        closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutsideParent
        onClosed: tip.pinned = false
        enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Ui.fast; easing.type: Easing.OutCubic } }
        background: Rectangle {
            color: Qt.tint(roles.background, Qt.alpha(roles.text, .07))
            border.color: Ui.lineStrong
            radius: Ui.radius - 2
        }
        contentItem: Column {
            id: column
            spacing: Ui.px(5)
            AppText {
                visible: tip.title !== ""
                width: Math.min(implicitWidth, card.room - card.leftPadding - card.rightPadding)
                text: tip.title
                font.weight: Font.DemiBold
                wrapMode: Text.Wrap
            }
            AppText {
                width: Math.min(implicitWidth, card.room - card.leftPadding - card.rightPadding)
                text: tip.body
                small: true
                muted: true
                wrapMode: Text.Wrap
                lineHeight: 1.15
            }
        }
        HoverHandler { id: cardHover; onHoveredChanged: if (!hovered) linger.restart() }
    }
}
