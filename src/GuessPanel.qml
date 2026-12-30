import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// A subject the last notice did not have: a bet, planned as any other, or
// one only likely to come, which weighs by how likely. Its topics are typed
// in one box, a full stop after each, and shown as they will be added.
Panel {
    id: panel
    property var app
    property var linked: []
    property string kind: "bet"       // "bet" or "likely"
    property string chance: "medium"
    property int level: 1
    readonly property var preview: opened ? backend.guessPreview(name.text, area.text) : ({ valid: false, topics: [], count: 0, problem: "", questions: [] })
    title: qsTr("Add a subject outside the notice")
    subtitle: qsTr("For a subject the last notice did not have but you expect in the next one.")
    multiline: true
    firstFocus: name
    onAboutToShow: {
        linked = []
        name.text = ""
        area.text = ""
        kind = "bet"
        chance = "medium"
        level = 1
    }
    onAccepted: if (preview.valid && backend.addGuess(name.text, area.text, kind === "bet" ? "bet" : chance, level, linked)) close()

    FormRow {
        label: qsTr("Kind")
        labelWidth: Ui.px(100)
        Choice {
            objectName: "guessKind"
            label: qsTr("Kind")
            options: [{ value: "bet", text: qsTr("Bet") }, { value: "likely", text: qsTr("Likely") }]
            value: panel.kind
            onPicked: v => panel.kind = v
        }
        HelpTip { body: qsTr("A bet is planned exactly as the notice's subjects, and counts in everything. A likely subject weighs less, comes once a cycle at most, and stays out of the syllabus seen and the estimated score. When the notice comes out, both are confirmed or leave the plan.") }
        Item { Layout.fillWidth: true }
    }
    FormRow {
        visible: panel.kind === "likely"
        label: qsTr("Chance")
        labelWidth: Ui.px(100)
        Choice {
            label: qsTr("Chance")
            options: [{ value: "high", text: qsTr("High") }, { value: "medium", text: qsTr("Medium") }, { value: "low", text: qsTr("Low") }]
            value: panel.chance
            onPicked: v => panel.chance = v
        }
        HelpTip { body: qsTr("How much it weighs against a subject of the notice: high as much, medium half, low a quarter.") }
        Item { Layout.fillWidth: true }
    }
    FormRow {
        label: qsTr("Name")
        labelWidth: Ui.px(100)
        AppField { id: name; objectName: "guessName"; Layout.fillWidth: true; placeholderText: qsTr("Information Security"); wrong: panel.preview.problem === qsTr("This subject is already in the plan.") }
    }
    FormRow {
        label: qsTr("Your level")
        labelWidth: Ui.px(100)
        LevelStepper { label: ""; value: panel.level; onChanged: by => panel.level = Math.max(0, Math.min(5, panel.level + by)) }
        Item { Layout.fillWidth: true }
    }
    AppText { text: qsTr("Topics"); small: true; font.weight: Font.Medium; Layout.topMargin: Ui.px(4) }
    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: Ui.px(130)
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
                objectName: "guessTopics"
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
                Accessible.name: qsTr("Topics")
                onCursorRectangleChanged: flick.reveal(cursorRectangle)
                Keys.onTabPressed: nextItemInFocusChain().forceActiveFocus(Qt.TabFocusReason)
            }
            AppText {
                visible: area.text === ""
                width: flick.width - Ui.px(8)
                text: qsTr("OWASP Top 10. OAuth 2.0 and OpenID Connect. JWT, SSO and SAML 2.0.")
                muted: true
                wrapMode: Text.Wrap
            }
        }
    }
    // What will be added, one chip a topic, so a wrong split shows at once.
    RowLayout {
        Layout.fillWidth: true
        spacing: Ui.px(8)
        visible: area.text.trim() !== "" || name.text.trim() !== ""
        Icon { glyph: panel.preview.valid ? G.check : G.info; size: Ui.small; color: panel.preview.valid ? roles.accent : roles.textMuted }
        AppText {
            objectName: "guessPreview"
            Layout.fillWidth: true
            text: panel.preview.problem || qsTr("%Ln topics will be added", "", panel.preview.count)
            muted: !panel.preview.valid
            small: true
            wrapMode: Text.Wrap
        }
    }
    Flickable {
        visible: panel.preview.count > 0
        Layout.fillWidth: true
        Layout.preferredHeight: Math.min(chips.implicitHeight, Ui.px(120))
        contentHeight: chips.implicitHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollMark {}
        Flow {
            id: chips
            width: parent.width - Ui.px(10)
            spacing: Ui.px(6)
            Repeater {
                model: panel.preview.topics
                delegate: Rectangle {
                    required property string modelData
                    required property int index
                    width: Math.min(chips.width, chip.implicitWidth + Ui.px(16))
                    height: chip.implicitHeight + Ui.px(8)
                    radius: Math.min(Ui.px(6), Ui.radius)
                    color: Qt.alpha(roles.text, .06)
                    AppText {
                        id: chip
                        anchors.centerIn: parent
                        width: Math.min(implicitWidth, chips.width - Ui.px(16))
                        text: (parent.index + 1) + ". " + parent.modelData
                        small: true
                        elide: Text.ElideRight
                    }
                }
            }
        }
    }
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
    buttons: [AppButton { objectName: "guessAdd"; primary: true; enabled: panel.preview.valid; glyph: panel.kind === "bet" ? G.target : G.trend; text: qsTr("Add to the plan"); key: "Ctrl+Enter"; onClicked: panel.accepted() }]
}
