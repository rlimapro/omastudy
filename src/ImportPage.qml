import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// From a PDF to a plan: pick the file, pick the role, check what was read.
Item {
    id: page
    property var app
    readonly property string step: importer.step
    readonly property var view: importer.view
    property int role: -1
    readonly property var row: step === "draft" && list.count && list.currentIndex >= 0 && list.currentIndex < importer.rows.count && importer.rows.revision >= 0 ? importer.rows.at(list.currentIndex) : null

    onStepChanged: load()
    function load() {
        role = importer.roles.length && importer.roles[0].suggested ? 0 : -1
        typed.text = ""
        if (step === "draft")
            list.currentIndex = Math.max(0, importer.view.pending ? importer.nextPending(-1) : 0)
    }
    function move(by) {
        if (step === "role")
            role = !importer.roles.length ? -1 : Math.max(0, Math.min(importer.roles.length - 1, role + by))
        else if (step === "draft" && list.count)
            list.currentIndex = Math.max(0, Math.min(list.count - 1, list.currentIndex + by))
    }
    function enter() {
        if (step === "idle")
            importer.choose()
        else if (step === "consent")
            importer.agree()
        else if (step === "role")
            confirm()
        else if (step === "failed" && view.document)
            importer.retry()
        else if (step === "failed")
            importer.choose()
        else if (row && row.row === "item")
            importer.settle(row, true)
        else if (row)
            edit()
    }
    function confirm() {
        const name = typed.text.trim() || (role >= 0 ? importer.roles[role].name : "")
        if (name)
            importer.pickRole(name)
        else
            typed.forceActiveFocus(Qt.TabFocusReason)
    }
    function edit() {
        if (row && row.row === "topic")
            app.editImported("importTopic", row)
        else if (row && row.row === "subject")
            app.editImported("importSubject", row)
    }
    function add() {
        if (row && row.row)
            app.editImported("importNewTopic", { subject: row.subject })
    }
    function remove() { if (row) importer.remove(row) }
    function pending() {
        const next = importer.nextPending(list.currentIndex)
        if (next >= 0)
            list.currentIndex = next
    }
    function original() {
        const quotes = row ? row.quotes : []
        importer.showPage(quotes.length ? quotes[0].page : step === "role" && role >= 0 ? importer.roles[role].page : 0)
    }
    function usePasted() {
        clipboard.text = ""
        clipboard.paste()
        if (!importer.openText(clipboard.text))
            app.say(qsTr("Copy the text of the syllabus first."))
    }
    TextEdit { id: clipboard; visible: false; textFormat: TextEdit.PlainText }
    Connections {
        target: importer
        function onChanged() {
            if (list.count)
                list.currentIndex = Math.max(0, Math.min(list.count - 1, list.currentIndex))
        }
    }

    Flickable {
        id: scroll
        visible: page.step !== "draft"
        anchors.fill: parent
        contentHeight: Math.max(height, column.implicitHeight + 2 * Ui.margin)
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollMark {}
        ColumnLayout {
            id: column
            anchors.centerIn: parent
            width: Math.min(scroll.width - 2 * Ui.margin, Ui.px(600))
            spacing: Ui.px(14)
            AppText {
                Layout.fillWidth: true
                font.pixelSize: Ui.title
                font.bold: true
                wrapMode: Text.Wrap
                text: {
                    switch (page.step) {
                    case "consent": return qsTr("Before it is sent")
                    case "extracting": return qsTr("Reading the file")
                    case "identifying": return qsTr("Finding out about the exam and its roles")
                    case "role": return importer.roles.length && importer.roles[0].suggested ? qsTr("Is this your role?") : qsTr("Which role is yours?")
                    case "reading": return qsTr("Reading the tests and the topics")
                    case "failed": return qsTr("The syllabus couldn't be read")
                    }
                    return qsTr("Import the syllabus")
                }
            }
            AppText {
                Layout.fillWidth: true
                visible: text !== ""
                wrapMode: Text.Wrap
                muted: page.step !== "failed"
                text: {
                    switch (page.step) {
                    case "idle": return qsTr("Choose the PDF the exam published. Claude reads it, you say which role is yours, and then you check the subjects and topics before the plan exists.")
                    case "consent": return qsTr("The text of this document goes to Claude, through the Claude Code installed here and your own plan. It uses part of your plan's limit. Nothing about you or your studies goes with it. The privacy settings of your Claude account apply.")
                    case "identifying": return qsTr("It takes about half a minute. You can leave this screen.")
                    case "reading": return qsTr("It takes a few minutes. You can leave this screen; a notification tells you when it is ready.")
                    case "role": return page.view.organization || ""
                    case "failed": return page.view.error
                    }
                    return ""
                }
            }
            AppText {
                Layout.fillWidth: true
                visible: text !== ""
                text: page.step === "consent" || importer.busy || (page.step === "failed" && page.view.document) ? page.view.file + (page.step === "consent" ? ", " + page.view.pages : "") : ""
                wrapMode: Text.WrapAnywhere
            }
            AppText { visible: importer.busy; text: Ui.clock(importer.seconds); font.pixelSize: Math.round(Ui.base * 2.4); muted: true }
            AppText { Layout.fillWidth: true; visible: page.step === "role" && text !== ""; text: page.view.note || ""; color: roles.warning; wrapMode: Text.Wrap }

            AppText { Layout.fillWidth: true; visible: page.step === "role" && text !== ""; text: page.view.examPast || ""; color: roles.warning; wrapMode: Text.Wrap }

            ColumnLayout {
                visible: page.step === "role"
                Layout.fillWidth: true
                spacing: 0
                Repeater {
                    model: page.step === "role" ? importer.roles : []
                    delegate: Item {
                        id: line
                        required property var modelData
                        required property int index
                        Layout.fillWidth: true
                        implicitHeight: words.implicitHeight + Ui.px(20)
                        Accessible.role: Accessible.ListItem
                        Accessible.name: modelData.name
                        RowGround {
                            current: line.modelData.suggested
                            cursor: line.index === page.role && !typed.activeFocus
                            onClicked: page.role = line.index
                            onDoubleClicked: { page.role = line.index; page.confirm() }
                        }
                        Column {
                            id: words
                            anchors.verticalCenter: parent.verticalCenter
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.margins: Ui.px(12)
                            spacing: Ui.px(3)
                            AppText { width: parent.width; text: line.modelData.name; wrapMode: Text.Wrap }
                            AppText {
                                width: parent.width
                                visible: text !== ""
                                text: [line.modelData.vacancies, line.modelData.schooling, line.modelData.pay].filter(t => t).join(". ")
                                muted: true
                                small: true
                                wrapMode: Text.Wrap
                            }
                            AppText { width: parent.width; visible: text !== ""; text: line.modelData.reason; small: true; wrapMode: Text.Wrap }
                        }
                    }
                }
                AppField {
                    id: typed
                    objectName: "roleName"
                    Layout.fillWidth: true
                    Layout.topMargin: Ui.px(14)
                    placeholderText: qsTr("Or type the role as the syllabus names it")
                    onAccepted: page.confirm()
                }
            }

            Flow {
                Layout.fillWidth: true
                Layout.topMargin: Ui.px(6)
                spacing: Ui.px(10)
                AppButton { visible: page.step === "consent"; primary: true; text: qsTr("Send"); key: "Enter"; onClicked: page.enter() }
                AppButton { visible: page.step === "role"; primary: true; text: qsTr("Confirm"); key: "Enter"; onClicked: page.confirm() }
                AppButton { visible: page.step === "failed" && page.view.document; primary: true; text: qsTr("Try again"); key: "Enter"; onClicked: page.enter() }
                AppButton { visible: page.step === "idle" || page.step === "failed"; primary: page.step === "idle" || !page.view.document; text: qsTr("Choose the PDF"); key: page.step === "idle" || !page.view.document ? "Enter" : ""; onClicked: importer.choose() }
                AppButton { visible: page.step === "idle" || page.step === "failed"; text: qsTr("Use the copied text"); onClicked: page.usePasted() }
                AppButton { visible: page.step === "role" && page.view.hasPages; text: qsTr("See the page"); key: "O"; onClicked: page.original() }
                AppButton { visible: page.step === "failed" && page.view.document && page.view.role !== ""; text: qsTr("Read another role"); onClicked: importer.otherRole() }
                AppButton { visible: importer.busy; text: qsTr("Cancel"); onClicked: importer.cancel() }
                AppButton { visible: (page.step === "consent" || page.step === "role" || page.step === "failed") && page.view.document; text: qsTr("Give up"); onClicked: page.app.confirmDiscardImport() }
            }
        }
    }

    GridLayout {
        visible: page.step === "draft"
        anchors.fill: parent
        anchors.margins: Ui.margin
        anchors.bottomMargin: 0
        columns: Ui.wide ? 2 : 1
        columnSpacing: Ui.px(36)
        rowSpacing: Ui.px(16)
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: 58
            spacing: 0
            AppText { Layout.fillWidth: true; text: page.view.name || ""; font.pixelSize: Ui.title; font.bold: true }
            AppText {
                Layout.fillWidth: true
                Layout.topMargin: Ui.px(3)
                text: [page.view.subjects, page.view.topics, page.view.pending ? page.view.pendingText : qsTr("ready to create")].join(", ")
                color: page.view.pending ? roles.warning : roles.textMuted
                wrapMode: Text.Wrap
            }
            ListView {
                id: list
                objectName: "importList"
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.topMargin: Ui.px(12)
                clip: true
                model: importer.rows
                boundsBehavior: Flickable.StopAtBounds
                highlightMoveDuration: 0
                ScrollBar.vertical: ScrollMark {}
                delegate: Item {
                    id: item
                    required property var row
                    required property int index
                    readonly property bool head: row.row === "subject"
                    width: ListView.view.width - Ui.px(8)  // room for the scroll bar
                    height: Ui.px(head ? 42 : 30)
                    Accessible.role: Accessible.ListItem
                    Accessible.name: row.name + ", " + row.detail
                    RowGround { cursor: item.ListView.isCurrentItem; onClicked: list.currentIndex = item.index; onDoubleClicked: page.enter() }
                    AppText {
                        anchors.left: parent.left
                        anchors.leftMargin: Ui.px(item.head ? 9 : 24)
                        anchors.bottom: parent.bottom
                        anchors.bottomMargin: Ui.px(7)
                        width: parent.width - detail.width - Ui.px(item.head ? 28 : 43)
                        text: item.row.name
                        font.bold: item.head
                        color: item.row.row === "item" ? roles.warning : roles.text
                    }
                    AppText {
                        id: detail
                        anchors.right: parent.right
                        anchors.rightMargin: Ui.px(9)
                        anchors.bottom: parent.bottom
                        anchors.bottomMargin: Ui.px(7)
                        width: Math.min(implicitWidth, item.width / 2)
                        text: item.row.detail
                        color: item.row.row === "item" ? roles.warning : roles.textMuted
                        small: true
                    }
                }
            }
        }
        Flickable {
            Layout.fillWidth: true
            Layout.fillHeight: Ui.wide
            Layout.preferredWidth: 42
            Layout.preferredHeight: Ui.wide ? -1 : page.height * .4
            contentHeight: aside.implicitHeight + Ui.margin
            boundsBehavior: Flickable.StopAtBounds
            clip: true
            ScrollBar.vertical: ScrollMark {}
            ColumnLayout {
                id: aside
                width: parent.width - Ui.px(10)
                spacing: Ui.px(10)
                AppText { Layout.fillWidth: true; text: page.row ? page.row.row === "item" ? (page.row.left ? qsTr("Left out of the reading") : qsTr("Not found in the document")) : page.row.name : ""; font.bold: true; font.pixelSize: Math.round(Ui.base * 1.25); wrapMode: Text.Wrap }
                AppText {
                    Layout.fillWidth: true
                    visible: text !== ""
                    muted: true
                    wrapMode: Text.Wrap
                    text: !page.row ? "" : page.row.row === "subject" ? [page.row.detail, page.row.count].join(", ")
                        : page.row.row === "topic" ? ""
                        : page.row.left ? qsTr("This is in the document, next to topics of this subject, but no topic covers it. Keep it as a topic of its own, or ignore it.")
                                        : qsTr("Claude copied this, but it isn't in the document word for word. Look at the page before keeping it.")
                }
                Repeater {
                    model: page.row ? page.row.quotes : []
                    delegate: ColumnLayout {
                        id: quote
                        required property var modelData
                        Layout.fillWidth: true
                        spacing: Ui.px(2)
                        AppText { Layout.fillWidth: true; text: quote.modelData.text; wrapMode: Text.Wrap }
                        AppText { visible: quote.modelData.page > 0; text: qsTr("page %1").arg(quote.modelData.page); muted: true; small: true }
                    }
                }
                Flow {
                    Layout.fillWidth: true
                    spacing: Ui.px(10)
                    AppButton { visible: page.row !== null && page.row.row === "item"; primary: true; text: qsTr("Keep"); key: "Enter"; onClicked: importer.settle(page.row, true) }
                    AppButton { visible: page.row !== null && page.row.row === "item"; text: qsTr("Ignore"); key: "Del"; onClicked: importer.settle(page.row, false) }
                    AppButton { visible: page.view.hasPages && page.row !== null && page.row.quotes.length > 0; text: qsTr("See the page"); key: "O"; onClicked: page.original() }
                }
                AppText { visible: (page.view.warnings || []).length > 0; Layout.topMargin: Ui.px(16); text: qsTr("Worth knowing"); font.bold: true }
                Repeater {
                    model: page.view.warnings || []
                    delegate: AppText { required property string modelData; Layout.fillWidth: true; text: modelData; muted: true; small: true; wrapMode: Text.Wrap }
                }
                Flow {
                    Layout.fillWidth: true
                    Layout.topMargin: Ui.px(16)
                    spacing: Ui.px(10)
                    AppButton { objectName: "createImported"; primary: !page.view.pending; enabled: !page.view.pending; text: qsTr("Create the plan"); key: "Ctrl+Enter"; onClicked: page.app.saveForm() }
                    AppButton { text: qsTr("Read another role"); onClicked: page.app.confirmOtherRole() }
                    AppButton { text: qsTr("Give up"); onClicked: page.app.confirmDiscardImport() }
                }
            }
        }
    }
}
