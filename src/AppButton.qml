import QtQuick
import QtQuick.Templates as T

// Takes the keyboard by Tab, never by a click, so a click on the page doesn't
// steal Space from the session.
T.Button {
    id: button
    property string key          // still pressed, no longer shown
    property string glyph        // an icon before the text
    property bool primary: false
    property bool danger: false
    property bool bare: false    // just the text, a link
    property bool quiet: false   // no fill until hovered
    readonly property color ink: !enabled ? roles.textMuted : primary ? roles.onAccent : danger ? roles.danger
                                 : bare ? (hovered ? roles.text : roles.accent) : roles.text

    focusPolicy: Qt.TabFocus
    hoverEnabled: true
    implicitWidth: implicitContentWidth + leftPadding + rightPadding
    implicitHeight: implicitContentHeight + topPadding + bottomPadding
    horizontalPadding: bare ? 0 : text === "" ? Ui.px(9) : Ui.px(16)
    verticalPadding: bare ? Ui.px(2) : Ui.px(9)
    Accessible.name: text
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()
    scale: pressed && !bare ? .97 : 1
    Behavior on scale { NumberAnimation { duration: Ui.fast; easing.type: Easing.OutCubic } }

    background: Rectangle {
        visible: !button.bare
        radius: Ui.corner
        color: button.primary ? (button.enabled ? (button.hovered ? Qt.lighter(roles.accent, 1.08) : roles.accent) : Qt.alpha(roles.accent, .35))
             : button.danger ? Qt.alpha(roles.danger, button.hovered ? .18 : .1)
             : button.quiet ? (button.hovered ? Ui.hover : "transparent")
             : button.hovered ? Qt.alpha(roles.text, .1) : Qt.alpha(roles.text, .055)
        border.width: button.primary || button.quiet ? 0 : 1
        border.color: button.danger ? Qt.alpha(roles.danger, .3) : Ui.line
        Behavior on color { ColorAnimation { duration: Ui.fast } }
        Rectangle {
            visible: button.visualFocus
            anchors.fill: parent
            anchors.margins: -3
            color: "transparent"
            border.width: 2
            border.color: Qt.alpha(roles.accent, .7)
            radius: Ui.corner + 3
        }
    }
    contentItem: Item {
        implicitWidth: row.implicitWidth
        implicitHeight: Math.max(row.implicitHeight, Ui.px(18))
        Row {
            id: row
            anchors.centerIn: parent
            spacing: Ui.px(8)
            Icon {
                visible: button.glyph !== ""
                glyph: button.glyph
                color: button.ink
                size: Ui.base + 1
                anchors.verticalCenter: parent.verticalCenter
            }
            AppText {
                visible: button.text !== ""
                text: button.text
                color: button.ink
                small: button.bare
                font.weight: button.bare ? Font.Medium : Font.DemiBold
                anchors.verticalCenter: parent.verticalCenter
            }
        }
    }
}
