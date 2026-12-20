import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// The study material of a topic: the text, what backs it, and what was marked.
Item {
    id: page
    property var app
    readonly property var it: library.current
    readonly property bool has: it.has || false
    readonly property bool here: library.busy !== "" && library.busyTopic === it.topic
    property bool listing: false       // the marks, beside the text
    property string picked             // the words selected, in the block under the cursor
    readonly property var row: list.count && list.currentIndex >= 0 && list.currentIndex < library.blocks.count && library.blocks.revision >= 0 ? library.blocks.at(list.currentIndex) : null
    readonly property var where: row ? { block: row.block, quote: picked } : null

    function load() {
        listing = false
        picked = ""
        const at = library.blocks.indexOf("block" + it.last)
        list.currentIndex = at >= 0 ? at : 0
        list.positionViewAtIndex(list.currentIndex, at > 0 ? ListView.Beginning : ListView.Contain)
    }
    function move(by) {
        if (!has) {
            rest.contentY = Math.max(0, Math.min(Math.max(0, rest.contentHeight - rest.height), rest.contentY + by * Ui.px(60)))
            return
        }
        picked = ""
        list.currentIndex = Math.max(0, Math.min(list.count - 1, list.currentIndex + by))
        place.restart()
    }
    function enter() { if (!has) app.askMaterial() }
    function highlight() { if (where) { library.mark("highlight", { block: where.block, quote: picked || plain(row) }, ""); picked = "" } }
    function plain(row) { return row.text.replace(/[*_`#|]/g, "").split("\n").map(t => t.replace(/^\s*-\s+/, "").trim()).filter(t => t).join("\n") }
    function write(mode) { if (where) app.writeOn(mode, where, mode === "block" ? row.text : "") }
    function explain() { if (where) app.withClaude(() => library.ask(where, "")) }
    function card() { if (row) app.cardFrom(it.topic, picked || plain(row)) }
    Timer { id: place; interval: 800; onTriggered: if (page.row) library.keepPlace(page.row.block) }

    // Nothing written yet: the sources, and the request.
    Flickable {
        id: rest
        visible: !page.has
        anchors.fill: parent
        contentHeight: start.implicitHeight + 2 * Ui.margin
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollMark {}
        ColumnLayout {
            id: start
            y: Ui.margin
            anchors.horizontalCenter: parent.horizontalCenter
            width: Math.min(parent.width - 2 * Ui.margin, Ui.px(680))
            spacing: Ui.px(14)
            AppText { Layout.fillWidth: true; text: page.it.name || ""; font.pixelSize: Ui.title; font.bold: true; wrapMode: Text.Wrap }
            AppText { Layout.fillWidth: true; Layout.topMargin: -Ui.px(11); text: page.it.subject || ""; muted: true }
            AppText { Layout.fillWidth: true; text: page.it.law ? qsTr("This topic is about a law. Attach its text, or look for the official one, before asking for the material.") : qsTr("Claude writes a text of 10 to 15 minutes on what the syllabus asks of this topic. With sources, the app checks each quote word for word; without them, the text is marked as not verified."); muted: true; wrapMode: Text.Wrap }
            SourceList { app: page.app; Layout.fillWidth: true }
            Flow {
                Layout.fillWidth: true
                Layout.topMargin: Ui.px(6)
                spacing: Ui.px(10)
                AppButton { visible: !page.here; primary: !page.it.law || (page.it.sources || []).length > 0; text: qsTr("Write the material"); key: "G"; onClicked: page.app.askMaterial() }
                AppButton { visible: page.here && library.busy !== "download"; text: qsTr("Cancel"); onClicked: library.cancel() }
            }
        }
    }

    GridLayout {
        visible: page.has
        anchors.fill: parent
        anchors.margins: Ui.margin
        anchors.bottomMargin: 0
        columns: Ui.wide ? 2 : 1
        columnSpacing: Ui.px(30)
        ColumnLayout {
            visible: Ui.wide || !page.listing
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0
            AppText { Layout.fillWidth: true; text: page.it.name || ""; font.pixelSize: Ui.title; font.bold: true }
            AppText { Layout.fillWidth: true; Layout.topMargin: Ui.px(3); text: [page.it.subject, page.it.checked].filter(t => t).join(". "); muted: true }
            AppText { Layout.fillWidth: true; Layout.topMargin: Ui.px(6); visible: page.here || library.error !== ""; text: page.here ? qsTr("Claude is working on it, %1").arg(Ui.clock(library.seconds)) : library.error; color: page.here ? roles.textMuted : roles.warning; wrapMode: Text.Wrap }
            ListView {
                id: list
                objectName: "blockList"
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.topMargin: Ui.px(12)
                clip: true
                model: library.blocks
                boundsBehavior: Flickable.StopAtBounds
                highlightMoveDuration: 0
                cacheBuffer: 4000
                ScrollBar.vertical: ScrollMark {}
                delegate: Item {
                    id: item
                    required property var row
                    required property int index
                    readonly property bool on: ListView.isCurrentItem
                    width: Math.min(ListView.view.width - Ui.px(12), Ui.px(720))
                    height: inside.implicitHeight + Ui.px(row.kind === "titulo" ? 8 : 14)
                    Rectangle { visible: item.on; width: 2; height: parent.height - Ui.px(8); color: roles.accent }
                    ColumnLayout {
                        id: inside
                        x: Ui.px(12)
                        width: parent.width - Ui.px(12)
                        spacing: Ui.px(4)
                        AppText { visible: text !== ""; Layout.topMargin: item.index ? Ui.px(16) : 0; text: item.row.section; color: roles.accent; small: true }
                        TextEdit {
                            id: body
                            Layout.fillWidth: true
                            readOnly: true
                            selectByMouse: true
                            activeFocusOnPress: false
                            textFormat: item.row.kind === "titulo" ? TextEdit.PlainText : TextEdit.RichText
                            text: item.row.kind === "titulo" ? item.row.text : item.row.html
                            wrapMode: TextEdit.Wrap
                            color: roles.text
                            selectionColor: roles.accent
                            selectedTextColor: roles.onAccent
                            font.pixelSize: Math.round(Ui.base * (item.row.kind === "titulo" ? 1.35 : 1.2))
                            font.bold: item.row.kind === "titulo"
                            horizontalAlignment: item.row.kind === "formula" ? TextEdit.AlignHCenter : TextEdit.AlignLeft
                            Accessible.name: item.row.text
                            onSelectedTextChanged: {
                                if (selectedText) {
                                    list.currentIndex = item.index
                                    page.picked = selectedText
                                } else if (item.on) {
                                    page.picked = ""
                                }
                            }
                            TapHandler { onTapped: list.currentIndex = item.index }
                        }
                        Connections {
                            target: page
                            function onPickedChanged() { if (!page.picked && body.selectedText) body.deselect() }
                        }
                        AppText { visible: item.row.state === "nao_verificado"; text: item.row.stateName; color: roles.warning; small: true }
                        AppText {
                            Layout.fillWidth: true
                            visible: item.on && text !== ""
                            text: item.row.cited.map(c => "“" + c.quote + "” " + c.title + (c.page > 1 ? ", " + qsTr("page %1").arg(c.page) : "")).join("\n")
                            muted: true
                            small: true
                            wrapMode: Text.Wrap
                        }
                    }
                }
                footer: ColumnLayout {
                    width: Math.min(list.width - Ui.px(12), Ui.px(720))
                    spacing: Ui.px(12)
                    AppText { Layout.topMargin: Ui.px(22); visible: (page.it.gaps || []).length > 0; text: qsTr("What the sources don't cover"); font.bold: true }
                    Repeater { model: page.it.gaps || []; delegate: AppText { required property string modelData; Layout.fillWidth: true; text: modelData; muted: true; wrapMode: Text.Wrap } }
                    AppText { Layout.topMargin: Ui.px(10); visible: (page.it.questions || []).length > 0; text: qsTr("Questions to remember by"); font.bold: true }
                    Repeater {
                        model: page.it.questions || []
                        delegate: ColumnLayout {
                            id: asked
                            required property var modelData
                            property bool shown: false
                            Layout.fillWidth: true
                            spacing: Ui.px(3)
                            AppText { Layout.fillWidth: true; text: asked.modelData.question; wrapMode: Text.Wrap }
                            AppText { Layout.fillWidth: true; visible: asked.shown; text: asked.modelData.answer; muted: true; wrapMode: Text.Wrap }
                            AppButton { visible: !asked.shown; bare: true; text: qsTr("Show the answer"); onClicked: asked.shown = true }
                        }
                    }
                    AppButton { visible: (page.it.questions || []).length > 0; text: qsTr("Turn them into cards"); onClicked: library.questionsToCards() }
                    SourceList { app: page.app; Layout.fillWidth: true; Layout.topMargin: Ui.px(16) }
                    Flow {
                        Layout.fillWidth: true
                        Layout.bottomMargin: Ui.px(24)
                        spacing: Ui.px(10)
                        AppButton { visible: !page.here; text: qsTr("Write it again"); key: "G"; onClicked: page.app.askMaterial() }
                        AppButton { text: qsTr("Open as a PDF"); key: "Shift+O"; onClicked: page.app.exportMaterial() }
                        AppButton { text: qsTr("Delete the material"); onClicked: page.app.confirmRemoveMaterial() }
                    }
                }
            }
        }
        MarkList { visible: page.listing; app: page.app; Layout.fillHeight: true; Layout.fillWidth: !Ui.wide; Layout.preferredWidth: Ui.side; onPicked: mark => { const at = library.blocks.indexOf("block" + mark.block); if (at >= 0) { list.currentIndex = at; list.positionViewAtIndex(at, ListView.Center); if (!Ui.wide) page.listing = false } } }
    }
}
