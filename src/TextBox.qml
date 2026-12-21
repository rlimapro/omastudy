import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Several lines to type or paste into, under their label.
ColumnLayout {
    id: box
    property string label
    property string hint
    property alias area: edit
    property alias text: edit.text
    property int lines: 5
    Layout.fillWidth: true
    spacing: Ui.px(4)
    AppText { visible: text !== ""; text: box.label; muted: true }
    Rectangle {
        Layout.fillWidth: true
        implicitHeight: Ui.px(19) * box.lines + Ui.px(16)
        color: Qt.alpha(roles.text, .07)
        border.width: edit.activeFocus ? 2 : 0
        border.color: roles.accent
        radius: Ui.corner
        Rectangle { visible: !edit.activeFocus; anchors.bottom: parent.bottom; width: parent.width; height: 1; color: roles.control }
        Flickable {
            id: flick
            anchors.fill: parent
            anchors.margins: Ui.px(8)
            contentHeight: edit.height
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollMark {}
            TextEdit {
                id: edit
                width: flick.width - Ui.px(8)
                height: Math.max(implicitHeight, flick.height)
                color: roles.text
                selectionColor: roles.accent
                selectedTextColor: roles.onAccent
                font.pixelSize: Ui.base
                textFormat: TextEdit.PlainText
                wrapMode: TextEdit.Wrap
                selectByMouse: true
                activeFocusOnTab: true
                Accessible.name: box.label
                Keys.onTabPressed: nextItemInFocusChain().forceActiveFocus(Qt.TabFocusReason)
                onCursorRectangleChanged: {
                    if (cursorRectangle.y < flick.contentY)
                        flick.contentY = cursorRectangle.y
                    else if (cursorRectangle.y + cursorRectangle.height > flick.contentY + flick.height)
                        flick.contentY = cursorRectangle.y + cursorRectangle.height - flick.height
                }
            }
            AppText { visible: edit.text === "" && box.hint !== ""; width: edit.width; text: box.hint; muted: true; wrapMode: Text.Wrap }
        }
    }
}
