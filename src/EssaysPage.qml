import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// The essay prompts: the user's own and the ones Claude suggests.
Item {
    id: page
    property var app
    property int task: 0  // today's, when one is being chosen for it
    property var part: undefined
    readonly property var chosen: essays.parts.find(p => p.value === part) || essays.parts[0] || null
    readonly property var row: list.count && list.currentIndex >= 0 && list.currentIndex < essays.rows.count && essays.rows.revision >= 0 ? essays.rows.at(list.currentIndex) : null

    function move(by) { if (list.count) list.currentIndex = Math.max(0, Math.min(list.count - 1, list.currentIndex + by)) }
    function enter() {
        if (!row)
            return
        const prompt = row.row === "suggestion" ? essays.keep(row) : row.prompt
        if (prompt && row)
            app.openEssay(prompt, task)
    }
    function add() { app.newPrompt(chosen ? chosen.value : 0) }
    function suggest() { app.askFirst(() => essays.suggest(chosen ? chosen.value : 0)) }
    function remove() {
        if (row && row.row === "prompt")
            app.confirmRemovePrompt(row)
        else if (row)
            essays.drop()
    }
    Connections {
        target: essays
        function onChanged() { if (list.count) list.currentIndex = Math.max(0, Math.min(list.count - 1, list.currentIndex)) }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Ui.margin
        anchors.bottomMargin: 0
        spacing: 0
        PageHead {
            eyebrow: qsTr("Writing")
            title: qsTr("Essays")
            subtitle: !page.chosen ? qsTr("This exam has no essay, but you can practice all the same.") : page.task ? qsTr("Choose a prompt to write now.") : page.chosen.detail
            Loading { running: essays.busy === "suggesting"; kind: "essay-suggesting"; guess: 45; failed: essays.error !== ""; name: qsTr("Looking for three prompts") }
            AppButton { visible: essays.busy === "suggesting"; text: qsTr("Cancel"); onClicked: essays.cancel() }
            AppButton { visible: essays.busy !== "suggesting"; primary: list.count === 0; enabled: essays.busy === ""; glyph: G.sparkle; text: qsTr("Suggest prompts"); key: "M"; onClicked: page.suggest() }
            AppButton { glyph: G.plus; text: qsTr("My own prompt"); key: "N"; onClicked: page.add() }
        }
        Choice {
            visible: essays.parts.length > 1
            Layout.fillWidth: true
            Layout.topMargin: Ui.px(14)
            label: qsTr("Test")
            options: essays.parts
            value: page.chosen ? page.chosen.value : undefined
            onPicked: v => page.part = v
        }
        AppText { Layout.fillWidth: true; Layout.topMargin: Ui.px(10); visible: essays.error !== ""; text: essays.error; color: roles.warning; wrapMode: Text.Wrap }
        PlanPane {
            Layout.topMargin: Ui.px(20)
            visible: list.count > 0
            ListView {
                id: list
                objectName: "essayList"
                Layout.fillWidth: true
                Layout.fillHeight: true
                                        clip: true
                model: essays.rows
                boundsBehavior: Flickable.StopAtBounds
                highlightMoveDuration: 0
                ScrollBar.vertical: ScrollMark {}
                delegate: Item {
                    id: item
                    required property var row
                    required property int index
                    readonly property bool fresh: row.row === "suggestion"
                    width: ListView.view.width
                    height: words.implicitHeight + Ui.px(24)
                    Accessible.role: Accessible.ListItem
                    Accessible.name: [row.title, row.detail, row.state].filter(t => t).join(", ")
                    RowGround { current: item.fresh; cursor: item.ListView.isCurrentItem; onClicked: list.currentIndex = item.index; onDoubleClicked: page.enter() }
                    Column {
                        id: words
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.margins: Ui.px(12)
                        spacing: Ui.px(3)
                        Item {
                            width: parent.width
                            height: title.implicitHeight
                            AppText { id: title; anchors.left: parent.left; width: parent.width - state.width - Ui.px(12); text: item.row.title; font.weight: Font.Medium }
                            AppText { id: state; anchors.right: parent.right; anchors.baseline: title.baseline; text: item.fresh ? qsTr("suggested") : item.row.state; muted: true; small: true }
                        }
                        AppText {
                            width: parent.width
                            text: item.row.text
                            muted: true
                            small: true
                            wrapMode: Text.Wrap
                            maximumLineCount: item.ListView.isCurrentItem ? 14 : 2
                            elide: Text.ElideRight
                        }
                        AppText { width: parent.width; visible: item.fresh && text !== ""; text: item.row.detail || ""; small: true; wrapMode: Text.Wrap }
                    }
                }
            }
        }
        Item {
            visible: list.count === 0
            Layout.fillWidth: true
            Layout.fillHeight: true
            PlanEmpty {
                anchors.centerIn: parent
                width: Math.min(parent.width, Ui.px(380))
                glyph: G.edit
                title: qsTr("No prompts yet")
                text: qsTr("Ask for suggestions, or write your own prompt.")
            }
        }
    }
}
