import QtQuick
import QtQuick.Templates as T

// Takes the keyboard by Tab, never by a click, so a click on the page doesn't
// steal Space from the session.
T.Button {
    id: button
    property string key
    property bool primary: false
    property bool danger: false
    property bool bare: false  // just the text, for the rows of keys and links
    readonly property color ink: !enabled ? roles.textMuted : primary ? roles.onAccent : danger ? roles.danger
                                 : bare && !hovered ? roles.textMuted : roles.text

    focusPolicy: Qt.TabFocus
    hoverEnabled: true
    implicitWidth: implicitContentWidth + leftPadding + rightPadding
    implicitHeight: implicitContentHeight + topPadding + bottomPadding
    horizontalPadding: bare ? 0 : Ui.px(13)
    verticalPadding: bare ? Ui.px(3) : Ui.px(7)
    Accessible.name: text
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()

    background: Rectangle {
        color: button.bare ? "transparent" : button.primary && button.enabled ? roles.accent : button.hovered ? roles.card : "transparent"
        border.width: button.bare || (button.primary && button.enabled) ? 0 : 1
        border.color: roles.control
        radius: theme.radius
        Rectangle {
            visible: button.visualFocus
            anchors.fill: parent
            anchors.margins: -3
            color: "transparent"
            border.width: 2
            border.color: roles.text
            radius: theme.radius ? theme.radius + 3 : 0
        }
    }
    contentItem: Item {
        implicitWidth: row.implicitWidth
        implicitHeight: row.implicitHeight
        Row {
            id: row
            anchors.centerIn: parent
            spacing: Ui.px(button.bare ? 6 : 9)
            layoutDirection: button.bare ? Qt.RightToLeft : Qt.LeftToRight
            AppText {
                text: button.text
                color: button.ink
                small: button.bare
                font.bold: button.primary
                anchors.verticalCenter: parent.verticalCenter
            }
            KeyCap {
                visible: button.key !== ""
                key: button.key
                ink: button.primary && button.enabled ? roles.onAccent : roles.textMuted
                line: button.primary && button.enabled ? roles.onAccent : roles.control
                anchors.verticalCenter: parent.verticalCenter
            }
        }
    }
}
