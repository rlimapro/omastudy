import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Panel {
    id: panel
    property var app
    property var linked: []
    readonly property var preview: opened ? backend.pastePreview(area.text) : ({ valid: false, text: "", questions: [] })
    title: qsTr("Paste the syllabus")
    subtitle: qsTr("# starts a subject. Each other line is a topic.")
    multiline: true
    firstFocus: area
    onAboutToShow: {
        linked = []
        if (area.text === "")
            area.paste()
    }
    onAccepted: if (preview.valid && backend.paste(area.text, linked)) { area.text = ""; close() }

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: Ui.px(260)
        color: "transparent"
        border.width: area.activeFocus ? 2 : 1
        border.color: area.activeFocus ? roles.text : roles.control
        radius: Ui.corner
        Flickable {
            id: flick
            anchors.fill: parent
            anchors.margins: Ui.px(9)
            contentHeight: area.height
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollMark {}
            function reveal(r) {
                if (r.y < contentY)
                    contentY = r.y
                else if (r.y + r.height > contentY + height)
                    contentY = r.y + r.height - height
            }
            TextEdit {
                id: area
                objectName: "pasteArea"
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
                Accessible.name: panel.title
                onCursorRectangleChanged: flick.reveal(cursorRectangle)
                Keys.onTabPressed: nextItemInFocusChain().forceActiveFocus(Qt.TabFocusReason)
            }
            AppText {
                visible: area.text === ""
                text: "# Português\nCrase\nConcordância verbal\n\n# Engenharia de Software\nPadrões de projeto"
                muted: true
            }
        }
    }
    AppText { objectName: "pastePreview"; Layout.fillWidth: true; visible: text !== ""; text: area.text.trim() ? panel.preview.text : ""; wrapMode: Text.Wrap }
    Repeater {
        model: panel.preview.questions
        delegate: AppCheck {
            required property var modelData
            Layout.fillWidth: true
            text: qsTr("“%1” is the same topic already in %2").arg(modelData.name).arg(modelData.other)
            checked: panel.linked.includes(modelData.key)
            onToggled: panel.linked = checked ? panel.linked.concat([modelData.key]) : panel.linked.filter(k => k !== modelData.key)
        }
    }
    buttons: [AppButton { primary: true; enabled: panel.preview.valid; text: qsTr("Add to the plan"); key: "Ctrl+Enter"; onClicked: panel.accepted() }]
}
