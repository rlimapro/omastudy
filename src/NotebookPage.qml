import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Every topic with something kept, or, as `notes`, what one topic has.
Item {
    id: page
    property var app
    property bool single: false
    readonly property var model: single ? notebook.rows : notebook.topics
    readonly property var it: notebook.current
    readonly property var row: list.count && list.currentIndex >= 0 && list.currentIndex < model.count && model.revision >= 0 ? model.at(list.currentIndex) : null
    readonly property bool here: notebook.busy !== "" && notebook.busyTopic === it.topic

    function move(by) { if (list.count) list.currentIndex = Math.max(0, Math.min(list.count - 1, list.currentIndex + by)) }
    function first() { list.currentIndex = 0; list.positionViewAtBeginning() }
    function enter() {
        if (!single)
            row ? app.openNotes(row.topic) : app.findTopic()
        else if (row)
            app.editNote(row)
    }
    function study() { app.openStudy(single ? it.topic : 0, 0) }
    function remove() { if (single && row) app.confirmRemoveNote(row) }
    Connections {
        target: notebook
        function onChanged() { if (list.count) list.currentIndex = Math.max(0, Math.min(list.count - 1, list.currentIndex)) }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Ui.margin
        anchors.bottomMargin: 0
        spacing: 0
        PageHead {
            eyebrow: page.single ? qsTr("Notebook") : qsTr("Your notes")
            title: page.single ? page.it.name || "" : qsTr("Notebook")
            subtitle: page.single ? page.it.subject || "" : list.count ? qsTr("The questions you got wrong, and the cards and summaries made from them.") : qsTr("Nothing kept yet. When you log questions with mistakes, you can attach the ones you got wrong. Or find a topic and start there.")
            AppButton { visible: page.single && list.count > 0; primary: true; glyph: G.refresh; text: qsTr("Review this"); key: "V"; onClicked: page.study() }
            AppButton { visible: !page.single; glyph: G.search; text: qsTr("Find a topic"); key: "/"; onClicked: page.app.findTopic() }
        }
        Flow {
            visible: page.single
            Layout.fillWidth: true
            Layout.topMargin: Ui.px(18)
            spacing: Ui.px(8)
            AppButton { glyph: G.link; text: qsTr("Attach questions"); key: "N"; onClicked: page.app.attach(page.it.topic, 0) }
            AppButton { glyph: G.plus; text: qsTr("New card"); key: "Shift+N"; onClicked: page.app.newCard() }
            AppButton { visible: !page.here; quiet: true; glyph: G.sparkle; text: page.it.fresh > 0 ? qsTr("Make it again with %Ln new mistakes", "", page.it.fresh) : qsTr("Ask Claude"); key: "G"; onClicked: page.app.askNotes() }
            Loading { running: page.here; kind: "notebook-" + notebook.busy; guess: 60; failed: notebook.error !== ""; name: qsTr("It is being written") }
            AppButton { visible: page.here; text: qsTr("Cancel"); onClicked: notebook.cancel() }
            HelpTip { Layout.alignment: Qt.AlignVCenter; title: qsTr("The notebook"); body: qsTr("What goes here: the questions worth more attention, such as those you got wrong again or that show a rule you want to fix. Each comes back in this topic's reviews, in 2, 7 and 21 days, and leaves after three right in a row; the others can stay in your question bank's notebook.\n\nAttach questions: paste them, # before each statement, * before the right choice, x before the one you marked.\nNew card: you write the front and the back.\nAsk Claude: cards or a summary of the topic, starting from the questions attached here, with your reasoning, if you want. It uses your plan's limit; check what it writes.") }
        }
        AppText { Layout.fillWidth: true; Layout.topMargin: Ui.px(10); visible: page.single && notebook.error !== ""; text: notebook.error; color: roles.warning; wrapMode: Text.Wrap }
        PlanPane {
            Layout.topMargin: Ui.px(20)
            visible: list.count > 0
            ListView {
                id: list
                objectName: page.single ? "noteList" : "notebookList"
                Layout.fillWidth: true
                Layout.fillHeight: true
                                        clip: true
                model: page.model
                boundsBehavior: Flickable.StopAtBounds
                highlightMoveDuration: 0
                ScrollBar.vertical: ScrollMark {}
                delegate: Item {
                    id: item
                    required property var row
                    required property int index
                    readonly property bool on: ListView.isCurrentItem
                    width: ListView.view.width
                    height: words.implicitHeight + Ui.px(20)
                    Accessible.role: Accessible.ListItem
                    Accessible.name: [row.name || row.title, row.detail].filter(t => t).join(", ")
                    RowGround { cursor: item.on; onClicked: list.currentIndex = item.index; onDoubleClicked: page.enter() }
                    Column {
                        id: words
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.margins: Ui.px(12)
                        spacing: Ui.px(3)
                        Item {
                            width: parent.width
                            height: name.implicitHeight
                            AppText { id: name; anchors.left: parent.left; width: parent.width - detail.width - Ui.px(12); text: item.row.name || item.row.title; font.weight: Font.Medium }
                            AppText { id: detail; anchors.right: parent.right; anchors.baseline: name.baseline; text: item.row.detail; muted: true; small: true }
                        }
                        AppText { width: parent.width; visible: text !== ""; text: page.single ? item.row.row === "mistake" ? qsTr("question you got wrong") : item.row.row === "card" ? qsTr("card") : "" : item.row.subject; muted: true; small: true }
                        // The one under the cursor opens in place.
                        AppText { width: parent.width; visible: page.single && item.on; text: page.single ? item.row.text || "" : ""; wrapMode: Text.Wrap }
                        AppText { width: parent.width; visible: page.single && item.on && text !== ""; text: [item.row.answer ? qsTr("Right: %1").arg(item.row.answer) : "", item.row.chosen ? qsTr("You marked: %1").arg(item.row.chosen) : "", item.row.reasoning ? qsTr("Your reasoning: %1").arg(item.row.reasoning) : ""].filter(t => t).join("\n"); muted: true; wrapMode: Text.Wrap }
                        AppText { visible: page.single && item.on && (item.row.made || false); text: qsTr("made by AI, not verified"); color: roles.warning; small: true }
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
                glyph: G.notebook
                title: page.single ? qsTr("Nothing here yet") : qsTr("Nothing kept yet")
                text: page.single ? qsTr("Attach the questions you got wrong, or write a card.") : qsTr("Mistakes you attach show up here, by topic.")
            }
        }
    }
}
