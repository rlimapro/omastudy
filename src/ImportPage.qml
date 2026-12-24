import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// From a PDF to a plan: pick the file, pick the role, check what was read.
Item {
    id: page
    objectName: "importPage"
    property var app
    readonly property string step: importer.step
    readonly property var view: importer.view
    property int role: -1
    readonly property bool amending: importer.amending
    // The last look before the plan: what it shares with the one at hand.
    property bool comparing: false
    readonly property bool changing: step === "draft" && amending
    // Dozens of roles are easier to find by typing.
    readonly property string sought: typed.text.trim().toLowerCase()
    readonly property var found: importer.roles.filter(r => !sought || (r.name + " " + r.area).toLowerCase().includes(sought))
    readonly property var row: step === "draft" && !amending && !comparing && list.count && list.currentIndex >= 0 && list.currentIndex < importer.rows.count && importer.rows.revision >= 0 ? importer.rows.at(list.currentIndex) : null

    onStepChanged: { comparing = false; load() }
    function create() {
        if (!comparing && importer.comparison.other !== undefined)
            comparing = true
        else if (!importer.matching)
            app.openImportPlan()
    }
    function load() {
        role = importer.roles.length && importer.roles[0].suggested ? 0 : -1
        typed.text = ""
        // What derives from the step may not have followed it yet.
        if (step === "draft" && amending)
            Qt.callLater(changes.load)
        else if (step === "draft")
            list.currentIndex = Math.max(0, importer.view.pending ? importer.nextPending(-1) : 0)
    }
    function move(by) {
        if (comparing)
            return beside.move(by)
        if (step === "role")
{
            role = !found.length ? -1 : Math.max(0, Math.min(found.length - 1, role + by))
            Qt.callLater(show)
        } else if (changing)
            changes.move(by)
        else if (step === "draft" && list.count)
            list.currentIndex = Math.max(0, Math.min(list.count - 1, list.currentIndex + by))
    }
    function show() {
        const line = lines.itemAt(role)
        if (!line)
            return
        const y = line.mapToItem(column, 0, 0).y + column.y
        if (y < scroll.contentY)
            scroll.contentY = Math.max(0, y - Ui.px(20))
        else if (y + line.height > scroll.contentY + scroll.height)
            scroll.contentY = y + line.height - scroll.height + Ui.px(20)
    }
    function enter() {
        if (comparing)
            return beside.toggle()
        if (changing)
            return changes.toggle()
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
        const name = role >= 0 && role < found.length ? found[role].name : typed.text.trim()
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
    function remove() { if (changing) changes.toggle(); else if (row) importer.remove(row) }
    function pending() {
        if (changing)
            return
        const next = importer.nextPending(list.currentIndex)
        if (next >= 0)
            list.currentIndex = next
    }
    function original() {
        if (changing)
            return changes.page()
        const quotes = row ? row.quotes : []
        importer.showPage(quotes.length ? quotes[0].page : step === "role" && role >= 0 ? (found[role] || {}).page || 0 : 0)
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
        clip: true
        anchors.fill: parent
        contentHeight: Math.max(height, column.implicitHeight + 2 * Ui.margin)
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollMark {}
        ColumnLayout {
            id: column
            x: Math.max(Ui.margin, (scroll.width - width) / 2)
            y: Ui.margin
            width: Math.min(scroll.width - 2 * Ui.margin, Ui.px(720))
            spacing: Ui.px(18)
            RowLayout {
                spacing: Ui.px(12)
                Rectangle {
                    implicitWidth: Ui.px(40)
                    implicitHeight: Ui.px(40)
                    radius: Ui.corner + 2
                    color: Qt.alpha(page.step === "failed" ? roles.warning : roles.accent, .13)
                    Icon { anchors.centerIn: parent; glyph: page.step === "failed" ? G.alert : page.step === "role" ? G.target : page.step === "consent" ? G.shield : G.pdf; color: page.step === "failed" ? roles.warning : roles.accent; size: Ui.heading }
                }
                AppText {
                    text: (page.amending ? qsTr("Update") : qsTr("Import")).toUpperCase()
                    color: roles.accent
                    font.pixelSize: Ui.caption
                    font.weight: Font.DemiBold
                    font.letterSpacing: Ui.px(1.2)
                }
            }
            AppText {
                Layout.fillWidth: true
                font.family: Ui.displayFamily
                font.pixelSize: Ui.title
                font.weight: Font.DemiBold
                font.letterSpacing: -0.4
                wrapMode: Text.Wrap
                text: {
                    switch (page.step) {
                    case "consent": return qsTr("Before it is sent")
                    case "extracting": return qsTr("Reading the file")
                    case "identifying": return qsTr("Finding out about the exam and its roles")
                    case "role": return importer.roles.length && importer.roles[0].suggested ? qsTr("Is this your role?") : qsTr("Which role is yours?")
                    case "reading": return page.amending ? qsTr("Looking for what changes") : qsTr("Reading the tests and the topics")
                    case "failed": return qsTr("The syllabus couldn't be read")
                    }
                    return page.amending ? qsTr("Update the plan") : qsTr("Import the syllabus")
                }
            }
            Choice {
                objectName: "importKind"
                Layout.fillWidth: true
                visible: backend.hasPlan && page.step === "idle"
                label: qsTr("What to do with it")
                options: [{ value: false, text: qsTr("New plan") }, { value: true, text: qsTr("Update “%1”").arg(backend.plan.name || "") }]
                value: page.amending
                onPicked: v => importer.amending = v
            }
            AppText {
                Layout.fillWidth: true
                visible: text !== ""
                wrapMode: Text.Wrap
                muted: page.step !== "failed"
                text: {
                    switch (page.step) {
                    case "idle": return page.amending ? qsTr("Choose an amendment, or the whole new notice. Claude reads it and you see each change, before and after, with the passage it comes from. What you have studied stays. The plan's subjects and topics go along with the document; your results don't.") : qsTr("Choose the PDF the exam published. Claude reads it, you say which role is yours, and then you check the subjects and topics before the plan exists.")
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
                font.weight: Font.Medium
                wrapMode: Text.WrapAnywhere
            }
            AppText { Layout.fillWidth: true; visible: text !== ""; text: page.view.part || ""; muted: true; wrapMode: Text.Wrap }
            // The way in: a large target that opens the file chooser.
            Card {
                visible: page.step === "idle"
                hoverable: true
                padding: Ui.px(30)
                spacing: Ui.px(10)
                onClicked: importer.choose()
                border.color: hovered ? Qt.alpha(roles.accent, .45) : Ui.lineStrong
                Rectangle {
                    Layout.alignment: Qt.AlignHCenter
                    implicitWidth: Ui.px(56)
                    implicitHeight: Ui.px(56)
                    radius: width / 2
                    color: Qt.alpha(roles.accent, .12)
                    Icon { anchors.centerIn: parent; glyph: G.pdf; color: roles.accent; size: Ui.title }
                }
                AppText { Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter; text: qsTr("Choose the exam's PDF"); font.weight: Font.DemiBold; font.pixelSize: Ui.base + 1 }
                AppText { Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter; text: qsTr("The notice, or an amendment to it"); muted: true; small: true }
            }
            Loading {
                objectName: "importLoading"
                running: importer.busy && !importer.matching
                kind: "import-" + (page.amending && page.step === "reading" ? "changes" : page.step)
                guess: page.step === "reading" ? 240 : page.step === "identifying" ? 60 : 15
                failed: page.step === "failed"
                name: page.step === "reading" ? qsTr("Claude is reading") : page.step === "identifying" ? qsTr("Claude is looking at the notice") : qsTr("Reading the file")
            }
            AppText { Layout.fillWidth: true; visible: page.step === "role" && text !== ""; text: page.view.note || ""; color: roles.warning; wrapMode: Text.Wrap }

            AppText { Layout.fillWidth: true; visible: page.step === "role" && text !== ""; text: page.view.examPast || ""; color: roles.accent; wrapMode: Text.Wrap }

            Choice {
                objectName: "importTwin"
                Layout.fillWidth: true
                visible: page.step === "role" && page.view.twin !== ""
                label: qsTr("What to do with it")
                options: [{ value: true, text: qsTr("Update “%1”").arg(page.view.twin) }, { value: false, text: qsTr("Create another plan") }]
                value: page.amending
                onPicked: v => importer.update(v)
            }
            AppText { Layout.fillWidth: true; visible: page.step === "role" && page.view.twin !== ""; text: page.amending ? qsTr("You already have a plan for this exam. What you have studied in it stays, and you see each change before it is made.") : qsTr("The two plans will share what you know of each topic."); muted: true; wrapMode: Text.Wrap }

            Card {
                visible: page.step === "role"
                padding: Ui.px(14)
                spacing: 0
                AppField {
                    id: typed
                    objectName: "roleName"
                    Layout.fillWidth: true
                    Layout.bottomMargin: Ui.px(10)
                    placeholderText: qsTr("Or type the role as the syllabus names it")
                    onTextEdited: page.role = page.found.length && page.sought ? 0 : -1
                    onAccepted: page.confirm()
                    Keys.onUpPressed: page.move(-1)
                    Keys.onDownPressed: page.move(1)
                }
                AppText { visible: importer.roles.length > 8; Layout.bottomMargin: Ui.px(6); text: qsTr("%1 of %2 roles").arg(page.found.length).arg(importer.roles.length); muted: true; small: true }
                Repeater {
                    id: lines
                    model: page.step === "role" ? page.found : []
                    delegate: Item {
                        id: line
                        required property var modelData
                        required property int index
                        Layout.fillWidth: true
                        implicitHeight: words.implicitHeight + Ui.px(22)
                        Accessible.role: Accessible.ListItem
                        Accessible.name: modelData.name
                        RowGround {
                            current: line.modelData.suggested
                            cursor: line.index === page.role && (!typed.activeFocus || page.sought !== "")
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
                            AppText { width: parent.width; text: line.modelData.name; font.weight: Font.Medium; wrapMode: Text.Wrap }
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
            }

            Flow {
                Layout.fillWidth: true
                Layout.topMargin: Ui.px(6)
                spacing: Ui.px(10)
                AppButton { visible: page.step === "consent"; primary: true; glyph: G.ai; text: qsTr("Send"); key: "Enter"; onClicked: page.enter() }
                AppButton { visible: page.step === "role"; primary: true; glyph: G.check; text: qsTr("Confirm"); key: "Enter"; onClicked: page.confirm() }
                AppButton { visible: page.step === "failed" && page.view.document; primary: true; glyph: G.refresh; text: qsTr("Try again"); key: "Enter"; onClicked: page.enter() }
                AppButton { visible: page.step === "idle" || page.step === "failed"; primary: page.step === "idle" || !page.view.document; glyph: G.pdf; text: qsTr("Choose the PDF"); key: page.step === "idle" || !page.view.document ? "Enter" : ""; onClicked: importer.choose() }
                AppButton { visible: page.step === "idle" || page.step === "failed"; quiet: true; glyph: G.document; text: qsTr("Use the copied text"); onClicked: page.usePasted() }
                AppButton { visible: page.step === "role" && page.view.hasPages; glyph: G.open; text: qsTr("See the page"); key: "O"; onClicked: page.original() }
                AppButton { visible: page.step === "failed" && page.view.document && page.view.role !== ""; text: qsTr("Read another role"); onClicked: importer.otherRole() }
                AppButton { visible: importer.busy; text: qsTr("Cancel"); onClicked: importer.cancel() }
                AppButton { visible: page.step === "failed" && page.amending && page.view.document && !page.view.role; text: qsTr("Read as a whole notice"); onClicked: importer.readAgain(true) }
                AppButton { visible: (page.step === "consent" || page.step === "role" || page.step === "failed") && page.view.document; quiet: true; text: qsTr("Give up"); onClicked: page.app.confirmDiscardImport() }
            }
        }
    }

    CompareView {
        id: beside
        objectName: "beside"
        visible: page.comparing
        info: importer.comparison
        anchors.fill: parent
        anchors.margins: Ui.margin
        anchors.bottomMargin: 0
        onToggled: link => importer.toggleLink(link)
        AppText {
            Layout.fillWidth: true
            visible: !importer.matching && !importer.comparison.matched && importer.comparison.unknown > 0
            text: qsTr("Claude can look for topics you already have under another name, so that you don't start them over. Only the names of topics and subjects are sent, and you confirm each pair.")
            muted: true
            wrapMode: Text.Wrap
        }
        Loading { running: importer.matching; kind: "import-matching"; guess: 60; name: qsTr("Looking for the same topics under other names") }
        AppText { Layout.fillWidth: true; visible: (importer.comparison.matched || false) && importer.comparison.rows.length > 0 && importer.comparison.rows[0].row === "topic"; text: qsTr("No other topic seems to be the same."); muted: true }
        Flow {
            Layout.fillWidth: true
            spacing: Ui.px(10)
            AppButton { visible: !importer.matching && !importer.comparison.matched && importer.comparison.unknown > 0; primary: true; glyph: G.sparkle; text: qsTr("Look for the same topics"); onClicked: importer.match() }
            AppButton { visible: importer.matching; text: qsTr("Cancel"); onClicked: importer.cancel() }
            AppButton { objectName: "compareContinue"; visible: !importer.matching; primary: importer.comparison.matched || !importer.comparison.unknown; text: qsTr("Continue"); key: "Ctrl+Enter"; onClicked: page.create() }
        }
    }
    AmendmentView {
        id: changes
        visible: page.changing
        app: page.app
        anchors.fill: parent
        anchors.margins: Ui.margin
        anchors.bottomMargin: 0
    }
    GridLayout {
        visible: page.step === "draft" && !page.amending && !page.comparing
        anchors.fill: parent
        anchors.margins: Ui.margin
        anchors.bottomMargin: 0
        columns: Ui.wide ? 2 : 1
        columnSpacing: Ui.px(48)
        rowSpacing: Ui.px(16)
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: 58
            spacing: 0
            PageHead { eyebrow: qsTr("Check the syllabus"); title: page.view.name || "" }
            AppText {
                Layout.fillWidth: true
                Layout.topMargin: Ui.px(5)
                text: [page.view.subjects, page.view.topics, page.view.pending ? page.view.pendingText : qsTr("ready to create")].join(", ")
                color: page.view.pending ? roles.warning : roles.textMuted
                wrapMode: Text.Wrap
            }
            ListView {
                id: list
                objectName: "importList"
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.topMargin: Ui.px(14)
                Layout.leftMargin: -Ui.inset
                Layout.rightMargin: -Ui.inset
                clip: true
                model: importer.amending ? null : importer.rows
                boundsBehavior: Flickable.StopAtBounds
                highlightMoveDuration: 0
                ScrollBar.vertical: ScrollMark {}
                delegate: Item {
                    id: item
                    required property var row
                    required property int index
                    readonly property bool head: row.row === "subject"
                    width: ListView.view.width
                    height: Ui.px(head ? 42 : 30)
                    Accessible.role: Accessible.ListItem
                    Accessible.name: row.name + ", " + row.detail
                    RowGround { cursor: item.ListView.isCurrentItem; onClicked: list.currentIndex = item.index; onDoubleClicked: page.enter() }
                    AppText {
                        anchors.left: parent.left
                        anchors.leftMargin: Ui.inset + Ui.px(item.head ? 0 : 16)
                        anchors.bottom: parent.bottom
                        anchors.bottomMargin: Ui.px(7)
                        width: parent.width - detail.width - Ui.px(item.head ? 36 : 52)
                        text: item.row.name
                        font.bold: item.head
                        color: item.row.row === "item" ? roles.warning : roles.text
                    }
                    AppText {
                        id: detail
                        anchors.right: parent.right
                        anchors.rightMargin: Ui.inset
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
                    AppButton { visible: page.row !== null && page.row.row === "item"; primary: true; glyph: G.check; text: qsTr("Keep"); key: "Enter"; onClicked: importer.settle(page.row, true) }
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
                    AppButton { objectName: "createImported"; primary: !page.view.pending; enabled: !page.view.pending; glyph: G.check; text: qsTr("Create the plan"); key: "Ctrl+Enter"; onClicked: page.app.saveForm() }
                    AppButton { text: qsTr("Read another role"); onClicked: page.app.confirmOtherRole() }
                    AppButton { quiet: true; text: qsTr("Give up"); onClicked: page.app.confirmDiscardImport() }
                }
            }
        }
    }
}
