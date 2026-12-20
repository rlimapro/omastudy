import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// A prompt of the user's own, pasted or typed.
Panel {
    id: panel
    property var app
    property int part: 0
    title: qsTr("My own prompt")
    subtitle: qsTr("Only the statement is needed. The aspects and their points come with the first marking.")
    multiline: true
    firstFocus: statement.area
    function openFor(test) {
        part = test
        name.text = ""
        statement.area.text = ""
        support.area.text = ""
        key.area.text = ""
        open()
    }
    onAccepted: {
        if (!statement.area.text.trim())
            return
        const prompt = essays.addPrompt(part, name.text, statement.area.text, support.area.text, key.area.text)
        if (prompt) {
            close()
            app.openEssay(prompt, 0)
        }
    }
    component Box: ColumnLayout {
        id: box
        property string label
        property alias area: edit
        property int lines: 5
        Layout.fillWidth: true
        spacing: Ui.px(4)
        AppText { text: box.label; muted: true }
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: Ui.px(17) * box.lines + Ui.px(16)
            color: "transparent"
            border.width: edit.activeFocus ? 2 : 1
            border.color: edit.activeFocus ? roles.text : roles.control
            radius: Ui.corner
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
            }
        }
    }
    Box { id: statement; label: qsTr("Statement"); lines: 7 }
    FormRow { label: qsTr("Title"); AppField { id: name; Layout.fillWidth: true; placeholderText: qsTr("may be left blank") } }
    Box { id: support; label: qsTr("Supporting texts, if any"); lines: 3 }
    Box { id: key; label: qsTr("The examiners' model answer, if you have it"); lines: 3 }
    buttons: [AppButton { primary: true; text: qsTr("Write it"); key: "Ctrl+Enter"; onClicked: panel.accepted() }]
}
