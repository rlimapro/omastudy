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

    readonly property int next: { library.current; backend.cycle; return page.single || !page.visible ? 0 : library.nextTopics().length }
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
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.topMargin: Ui.margin
        width: Math.min(parent.width - 2 * Ui.margin, Ui.px(760))
        spacing: 0
        AppText { Layout.fillWidth: true; text: page.single ? page.it.name || "" : qsTr("Notebook"); font.pixelSize: Ui.title; font.bold: true; wrapMode: Text.Wrap }
        AppText {
            Layout.fillWidth: true
            Layout.topMargin: Ui.px(3)
            text: page.single ? page.it.subject || "" : list.count ? qsTr("The questions you got wrong, and the cards and summaries made from them.") : qsTr("Nothing kept yet. When you log questions with mistakes, you can attach the ones you got wrong. Or find a topic and start there.")
            muted: true
            wrapMode: Text.Wrap
        }
        Flow {
            Layout.fillWidth: true
            Layout.topMargin: Ui.px(14)
            spacing: Ui.px(10)
            AppButton { visible: page.single; text: qsTr("Attach questions"); key: "N"; onClicked: page.app.attach(page.it.topic, 0) }
            AppButton { visible: page.single; text: qsTr("New card"); key: "Shift+N"; onClicked: page.app.newCard() }
            AppButton { visible: page.single && !page.here; text: page.it.fresh > 0 ? qsTr("Make it again with %Ln new mistakes", "", page.it.fresh) : qsTr("Ask Claude"); key: "G"; onClicked: page.app.askNotes() }
            AppButton { visible: page.single; text: qsTr("Study material"); key: "L"; onClicked: page.app.openMaterial(page.it.topic) }
            AppButton { visible: page.single && list.count > 0; text: qsTr("Review this"); key: "V"; onClicked: page.study() }
            AppButton { visible: !page.single; text: qsTr("Find a topic"); key: "/"; onClicked: page.app.findTopic() }
            AppButton { visible: !page.single && library.waiting === 0 && page.next > 0; text: qsTr("Material for the next %Ln topics", "", page.next); key: "M"; onClicked: page.app.askBatch() }
            AppText { visible: !page.single && library.busy === "material"; height: Ui.px(30); verticalAlignment: Text.AlignVCenter; text: qsTr("Claude is writing, %1").arg(Ui.clock(library.seconds)) + (library.waiting ? ", " + qsTr("%Ln more after this", "", library.waiting) : ""); muted: true }
            AppButton { visible: !page.single && library.busy === "material"; text: qsTr("Cancel"); onClicked: library.cancel() }
            AppText { visible: page.single && page.here; height: Ui.px(30); verticalAlignment: Text.AlignVCenter; text: qsTr("Claude is writing, %1").arg(Ui.clock(notebook.seconds)); muted: true }
            AppButton { visible: page.single && page.here; text: qsTr("Cancel"); onClicked: notebook.cancel() }
        }
        AppText { Layout.fillWidth: true; Layout.topMargin: Ui.px(10); visible: page.single && notebook.error !== ""; text: notebook.error; color: roles.warning; wrapMode: Text.Wrap }
        ListView {
            id: list
            objectName: page.single ? "noteList" : "notebookList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.topMargin: Ui.px(16)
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
                width: ListView.view.width - Ui.px(8)  // room for the scroll bar
                height: words.implicitHeight + Ui.px(18)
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
                        AppText { id: name; anchors.left: parent.left; width: parent.width - detail.width - Ui.px(12); text: item.row.name || item.row.title }
                        AppText { id: detail; anchors.right: parent.right; anchors.baseline: name.baseline; text: item.row.detail; muted: true; small: true }
                    }
                    AppText { width: parent.width; visible: text !== ""; text: page.single ? item.row.row === "mistake" ? qsTr("question you got wrong") : item.row.row === "card" ? qsTr("card") : "" : item.row.subject; muted: true; small: true }
                    // The one under the cursor opens in place.
                    AppText { width: parent.width; visible: page.single && item.on; text: page.single ? item.row.text || "" : ""; wrapMode: Text.Wrap }
                    AppText { width: parent.width; visible: page.single && item.on && text !== ""; text: [item.row.answer ? qsTr("Right: %1").arg(item.row.answer) : "", item.row.chosen ? qsTr("You marked: %1").arg(item.row.chosen) : "", item.row.reasoning ? qsTr("Your reasoning: %1").arg(item.row.reasoning) : ""].filter(t => t).join("\n"); muted: true; wrapMode: Text.Wrap }
                    AppText { visible: page.single && item.on && (item.row.made || false); text: qsTr("made by Claude, not verified"); color: roles.warning; small: true }
                }
            }
        }
    }
}
