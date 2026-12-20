import QtQuick
import QtQuick.Templates as T

T.TextField {
    id: field
    property bool wrong: false
    implicitWidth: Ui.px(220)
    implicitHeight: contentHeight + topPadding + bottomPadding
    leftPadding: Ui.px(9)
    rightPadding: Ui.px(9)
    topPadding: Ui.px(7)
    bottomPadding: Ui.px(7)
    color: enabled ? roles.text : roles.textMuted
    selectionColor: roles.accent
    selectedTextColor: roles.onAccent
    placeholderTextColor: roles.textMuted
    font.pixelSize: Ui.base
    selectByMouse: true
    Accessible.name: placeholderText
    onActiveFocusChanged: if (activeFocus && (focusReason === Qt.TabFocusReason || focusReason === Qt.BacktabFocusReason)) selectAll()

    AppText {
        visible: field.length === 0 && !field.preeditText
        x: field.leftPadding
        y: field.topPadding
        width: field.width - field.leftPadding - field.rightPadding
        text: field.placeholderText
        muted: true
    }
    background: Rectangle {
        color: "transparent"
        border.width: field.activeFocus ? 2 : 1
        border.color: field.wrong ? roles.danger : field.activeFocus ? roles.text : field.enabled ? roles.control : roles.border
        radius: Ui.corner
    }
}
