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
        color: field.enabled ? Qt.alpha(roles.text, .07) : "transparent"
        border.width: field.activeFocus ? 2 : field.wrong || !field.enabled ? 1 : 0
        border.color: field.wrong ? roles.danger : field.activeFocus ? roles.accent : roles.border
        radius: Ui.corner
        Rectangle { visible: field.enabled && !field.activeFocus && !field.wrong; anchors.bottom: parent.bottom; width: parent.width; height: 1; color: roles.control }
    }
}
