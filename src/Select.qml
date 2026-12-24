import QtQuick
import QtQuick.Templates as T

// One choice out of a list too long for a row of buttons: a field that opens
// the list under it.
T.AbstractButton {
    id: select
    property var options: []          // [{ value, text }]
    property var value
    property string placeholder
    signal picked(var value)
    readonly property var current: options.find(o => o.value === value)
    implicitWidth: Ui.px(220)
    implicitHeight: Ui.px(38)
    hoverEnabled: true
    Accessible.role: Accessible.ComboBox
    Accessible.name: current ? current.text : placeholder
    onClicked: list.opened ? list.close() : list.open()
    Keys.onSpacePressed: list.open()

    background: Rectangle {
        radius: Ui.corner + 2
        color: select.hovered ? Ui.hover : Ui.sunken
        border.color: select.activeFocus || list.opened ? roles.accent : Ui.line
    }
    contentItem: Item {
        AppText {
            anchors.left: parent.left
            anchors.leftMargin: Ui.px(12)
            anchors.right: arrow.left
            anchors.verticalCenter: parent.verticalCenter
            text: select.current ? select.current.text : select.placeholder
            muted: !select.current
            elide: Text.ElideRight
        }
        Icon { id: arrow; anchors.right: parent.right; anchors.rightMargin: Ui.px(10); anchors.verticalCenter: parent.verticalCenter; glyph: G.chevronDown; size: Ui.base; color: roles.textMuted }
    }
    T.Popup {
        id: list
        y: select.height + Ui.px(4)
        width: Math.max(select.width, Ui.px(200))
        padding: Ui.px(5)
        implicitHeight: Math.min(column.implicitHeight, Ui.px(320)) + topPadding + bottomPadding
        closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutsideParent
        enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Ui.fast; easing.type: Easing.OutCubic } }
        background: Rectangle { color: Qt.tint(roles.background, Qt.alpha(roles.text, .07)); border.color: Ui.lineStrong; radius: Ui.radius - 2 }
        contentItem: Flickable {
            clip: true
            contentHeight: column.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            Column {
                id: column
                width: parent.width
                Repeater {
                    model: select.options
                    delegate: Rectangle {
                        id: option
                        required property var modelData
                        readonly property bool on: modelData.value === select.value
                        width: column.width
                        height: Ui.px(34)
                        radius: Ui.radius - 6
                        color: optionHover.hovered ? Ui.hover : on ? Qt.alpha(roles.accent, .12) : "transparent"
                        HoverHandler { id: optionHover; cursorShape: Qt.PointingHandCursor }
                        TapHandler { onTapped: { list.close(); select.value = option.modelData.value; select.picked(option.modelData.value) } }
                        AppText { anchors.left: parent.left; anchors.leftMargin: Ui.px(10); anchors.verticalCenter: parent.verticalCenter; text: option.modelData.text; small: true; font.weight: option.on ? Font.DemiBold : Font.Normal }
                        Icon { visible: option.on; anchors.right: parent.right; anchors.rightMargin: Ui.px(10); anchors.verticalCenter: parent.verticalCenter; glyph: G.check; size: Ui.small; color: roles.accent }
                    }
                }
            }
        }
    }
}
