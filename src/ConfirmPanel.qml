import QtQuick
import QtQuick.Layouts

// Asks before what undo can't bring back. The safe answer has the keyboard.
Panel {
    id: panel
    property string text
    property string action
    property var run: null
    enterAccepts: false
    firstFocus: cancel
    function ask(heading, body, button, what) {
        title = heading
        text = body
        action = button
        run = what
        open()
    }
    AppText { Layout.fillWidth: true; text: panel.text; wrapMode: Text.Wrap }
    buttons: [
        AppButton { id: cancel; objectName: "cancel"; text: qsTr("Cancel"); key: "Esc"; onClicked: panel.close() },
        AppButton { objectName: "confirm"; danger: true; text: panel.action; onClicked: { panel.close(); panel.run() } }
    ]
}
