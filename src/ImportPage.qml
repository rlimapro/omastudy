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
            Flow {
                Layout.fillWidth: true
                visible: page.step === "role" && ((page.view.note || "") !== "" || (page.view.examPast || "") !== "")
                spacing: Ui.px(8)
                Pill {
                    visible: (page.view.examPast || "") !== ""
                    glyph: G.history
                    text: qsTr("Old notice")
                    ink: roles.accent
                    help: page.view.examPast || ""
                }
                Pill {
                    visible: (page.view.note || "") !== ""
                    glyph: G.alert
                    text: qsTr("Worth a look")
                    ink: roles.warning
                    help: page.view.note || ""
                }
            }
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

            ColumnLayout {
                visible: page.step === "role"
                Layout.fillWidth: true
                spacing: Ui.px(10)
                AppField {
                    id: typed
                    objectName: "roleName"
                    Layout.fillWidth: true
                    placeholderText: qsTr("Search, or type the role as the syllabus names it")
                    onTextEdited: page.role = page.found.length && page.sought ? 0 : -1
                    onAccepted: page.confirm()
                    Keys.onUpPressed: page.move(-1)
                    Keys.onDownPressed: page.move(1)
                }
                AppText { visible: importer.roles.length > 8; text: qsTr("%1 of %2 roles").arg(page.found.length).arg(importer.roles.length); muted: true; small: true }
                Repeater {
                    id: lines
                    model: page.step === "role" ? page.found : []
                    delegate: Rectangle {
                        id: line
                        required property var modelData
                        required property int index
                        readonly property bool chosen: index === page.role && (!typed.activeFocus || page.sought !== "")
                        readonly property bool best: !!modelData.suggested
                        Layout.fillWidth: true
                        implicitHeight: words.implicitHeight + Ui.px(30)
                        radius: Ui.radius
                        color: chosen ? Qt.alpha(roles.accent, .1) : lineHover.hovered ? Ui.hover : Ui.raised
                        border.width: chosen ? 2 : 1
                        border.color: chosen ? roles.accent : best ? Qt.alpha(roles.accent, .4) : Ui.line
                        Behavior on color { ColorAnimation { duration: Ui.fast } }
                        Accessible.role: Accessible.ListItem
                        Accessible.name: modelData.name
                        HoverHandler { id: lineHover; cursorShape: Qt.PointingHandCursor }
                        TapHandler { onTapped: page.role = line.index; onDoubleTapped: { page.role = line.index; page.confirm() } }
                        ColumnLayout {
                            id: words
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            anchors.leftMargin: Ui.px(18)
                            anchors.rightMargin: Ui.px(18)
                            spacing: Ui.px(10)
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: Ui.px(10)
                                // A radio mark: which one Enter confirms.
                                Rectangle {
                                    Layout.alignment: Qt.AlignVCenter
                                    implicitWidth: Ui.px(18); implicitHeight: implicitWidth; radius: width / 2
                                    color: "transparent"
                                    border.width: 2
                                    border.color: line.chosen ? roles.accent : Qt.alpha(roles.text, .3)
                                    Rectangle { anchors.centerIn: parent; visible: line.chosen; width: parent.width - Ui.px(8); height: width; radius: width / 2; color: roles.accent }
                                }
                                AppText { Layout.fillWidth: true; text: line.modelData.name; font.weight: Font.DemiBold; font.pixelSize: Ui.base + 1; wrapMode: Text.Wrap }
                                Rectangle {
                                    visible: line.best
                                    implicitWidth: bestRow.implicitWidth + Ui.px(16)
                                    implicitHeight: Ui.px(24)
                                    radius: height / 2
                                    color: Qt.alpha(roles.accent, .15)
                                    Row {
                                        id: bestRow
                                        anchors.centerIn: parent
                                        spacing: Ui.px(5)
                                        Icon { anchors.verticalCenter: parent.verticalCenter; glyph: G.sparkle; size: Ui.caption + 1; color: roles.accent }
                                        AppText { anchors.verticalCenter: parent.verticalCenter; text: qsTr("Suggested"); font.pixelSize: Ui.caption; font.weight: Font.DemiBold; color: roles.accent }
                                    }
                                }
                            }
                            Flow {
                                id: facts
                                Layout.fillWidth: true
                                Layout.leftMargin: Ui.px(28)
                                visible: children.length > 1 && (line.modelData.vacancies || line.modelData.schooling || line.modelData.pay)
                                spacing: Ui.px(16)
                                Repeater {
                                    model: [[G.people, line.modelData.vacancies], [G.school, line.modelData.schooling], [G.cash, line.modelData.pay]].filter(f => f[1])
                                    delegate: Row {
                                        required property var modelData
                                        spacing: Ui.px(6)
                                        Icon { id: factIcon; anchors.verticalCenter: parent.verticalCenter; glyph: parent.modelData[0]; size: Ui.base; color: roles.textMuted }
                                        // A long fact wraps inside the card instead of running out of it.
                                        AppText { anchors.verticalCenter: parent.verticalCenter; width: Math.min(implicitWidth, facts.width - factIcon.width - parent.spacing); text: parent.modelData[1]; small: true; muted: true; wrapMode: Text.Wrap }
                                    }
                                }
                            }
                            RowLayout {
                                visible: (line.modelData.reason || "") !== ""
                                Layout.fillWidth: true
                                Layout.leftMargin: Ui.px(28)
                                spacing: Ui.px(6)
                                Icon { Layout.alignment: Qt.AlignTop; glyph: G.ai; size: Ui.small; color: roles.accent }
                                AppText { Layout.fillWidth: true; text: line.modelData.reason || ""; small: true; wrapMode: Text.Wrap }
                            }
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
    // The review, one subject at a time: the subjects on the left, with what
    // is left to settle in each; on the right, the chosen one's topics.
    ColumnLayout {
        visible: page.step === "draft" && !page.amending && !page.comparing
        anchors.fill: parent
        anchors.margins: Ui.margin
        anchors.bottomMargin: Ui.px(12)
        spacing: Ui.px(16)
        readonly property int subject: page.row ? page.row.subject : 0
        id: review

        RowLayout {
            Layout.fillWidth: true
            spacing: Ui.px(16)
            PageHead { Layout.fillWidth: true; eyebrow: qsTr("Check the syllabus"); title: page.view.name || "" }
            AppButton { quiet: true; text: qsTr("Read another role"); onClicked: page.app.confirmOtherRole() }
            AppButton { objectName: "createImported"; primary: !page.view.pending; enabled: !page.view.pending; glyph: G.check; text: qsTr("Create the plan"); key: "Ctrl+Enter"; onClicked: page.app.saveForm() }
        }
        Flow {
            Layout.fillWidth: true
            spacing: Ui.px(8)
            Pill { glyph: G.syllabus; text: page.view.subjects || "" }
            Pill { glyph: G.numbered; text: page.view.topics || "" }
            Pill {
                glyph: page.view.pending ? G.alert : G.check
                text: page.view.pending ? page.view.pendingText : qsTr("Ready to create")
                ink: page.view.pending ? roles.warning : roles.success
                help: page.view.pending ? qsTr("Lines Claude wasn't sure of: copied not word for word, or left out of every topic. Keep or ignore each before the plan is created.") : ""
            }
            Pill {
                visible: (page.view.warnings || []).length > 0
                glyph: G.bulb
                text: qsTr("Worth knowing")
                ink: roles.accent
                help: (page.view.warnings || []).join("\n\n")
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Ui.px(16)

            // The subjects.
            Rectangle {
                Layout.preferredWidth: Ui.px(Ui.wide ? 290 : 220)
                Layout.fillHeight: true
                radius: Ui.panelRadius
                color: Ui.raised
                border.color: Ui.line
                ListView {
                    id: subjects
                    anchors.fill: parent
                    anchors.margins: Ui.px(8)
                    clip: true
                    spacing: Ui.px(2)
                    boundsBehavior: Flickable.StopAtBounds
                    model: page.view.subjectList || []
                    ScrollBar.vertical: ScrollMark {}
                    delegate: Rectangle {
                        id: one
                        required property var modelData
                        readonly property bool here: modelData.subject === review.subject
                        width: ListView.view.width
                        implicitHeight: oneText.implicitHeight + Ui.px(20)
                        radius: Ui.radius - 4
                        color: here ? Qt.alpha(roles.accent, .14) : oneHover.hovered ? Ui.hover : "transparent"
                        Behavior on color { ColorAnimation { duration: Ui.fast } }
                        HoverHandler { id: oneHover; cursorShape: Qt.PointingHandCursor }
                        TapHandler {
                            onTapped: {
                                for (let i = 0; i < importer.rows.count; ++i)
                                    if (importer.rows.at(i).row === "subject" && importer.rows.at(i).subject === one.modelData.subject) { list.currentIndex = i; break }
                            }
                        }
                        Rectangle { visible: one.here; width: Ui.px(3); height: parent.height - Ui.px(18); anchors.verticalCenter: parent.verticalCenter; radius: 2; color: roles.accent }
                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: Ui.px(14)
                            anchors.rightMargin: Ui.px(10)
                            spacing: Ui.px(8)
                            ColumnLayout {
                                id: oneText
                                Layout.fillWidth: true
                                spacing: Ui.px(2)
                                AppText { Layout.fillWidth: true; text: one.modelData.name; font.weight: one.here ? Font.DemiBold : Font.Medium; wrapMode: Text.Wrap; maximumLineCount: 2; elide: Text.ElideRight }
                                AppText { Layout.fillWidth: true; text: one.modelData.count; muted: true; font.pixelSize: Ui.caption; elide: Text.ElideRight }
                            }
                            Rectangle {
                                visible: one.modelData.pending > 0
                                implicitWidth: Math.max(implicitHeight, pendText.implicitWidth + Ui.px(10))
                                implicitHeight: Ui.px(20)
                                radius: height / 2
                                color: Qt.alpha(roles.warning, .2)
                                AppText { id: pendText; anchors.centerIn: parent; text: one.modelData.pending; font.pixelSize: Ui.caption; font.weight: Font.Bold; color: roles.warning }
                            }
                            Icon { visible: one.modelData.pending === 0; glyph: G.check; size: Ui.small; color: Qt.alpha(roles.success, .8) }
                        }
                    }
                }
            }

            // The chosen subject.
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: Ui.panelRadius
                color: Ui.raised
                border.color: Ui.line
                ListView {
                    id: list
                    objectName: "importList"
                    anchors.fill: parent
                    anchors.margins: Ui.px(10)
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
                        readonly property bool pending: row.row === "item"
                        readonly property bool shown: row.subject === review.subject
                        readonly property bool current: ListView.isCurrentItem
                        width: ListView.view.width
                        height: !shown ? 0 : head ? headBox.implicitHeight + Ui.px(18) : pending ? pendBox.implicitHeight + Ui.px(42) : Ui.px(40)
                        visible: shown
                        Accessible.role: Accessible.ListItem
                        Accessible.name: row.name + ", " + row.detail

                        // The subject's heading.
                        ColumnLayout {
                            id: headBox
                            visible: item.head
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.margins: Ui.px(12)
                            spacing: Ui.px(4)
                            AppText { Layout.fillWidth: true; text: item.row.name; font.family: Ui.displayFamily; font.pixelSize: Ui.heading + 2; font.weight: Font.DemiBold; wrapMode: Text.Wrap }
                            AppText { Layout.fillWidth: true; text: item.row.detail; muted: true; small: true }
                        }
                        // A topic.
                        Rectangle {
                            visible: !item.head && !item.pending
                            anchors.fill: parent
                            anchors.topMargin: 2
                            anchors.bottomMargin: 2
                            radius: Ui.radius - 4
                            color: item.current ? Qt.alpha(roles.accent, .12) : topicHover.hovered ? Ui.hover : "transparent"
                            HoverHandler { id: topicHover }
                            TapHandler { onTapped: list.currentIndex = item.index; onDoubleTapped: page.enter() }
                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: Ui.px(14)
                                anchors.rightMargin: Ui.px(12)
                                spacing: Ui.px(10)
                                Rectangle { implicitWidth: Ui.px(6); implicitHeight: implicitWidth; radius: width / 2; color: item.current ? roles.accent : Qt.alpha(roles.text, .3) }
                                AppText { Layout.fillWidth: true; text: item.row.name; elide: Text.ElideRight }
                                Rectangle {
                                    visible: (item.row.detail || "") !== ""
                                    implicitWidth: sizeText.implicitWidth + Ui.px(14)
                                    implicitHeight: Ui.px(20)
                                    radius: height / 2
                                    color: Qt.alpha(roles.text, .07)
                                    AppText { id: sizeText; anchors.centerIn: parent; text: item.row.detail || ""; font.pixelSize: Ui.caption; muted: true }
                                }
                            }
                        }
                        // A line to settle, with what to do with it right there.
                        Rectangle {
                            visible: item.pending
                            anchors.fill: parent
                            anchors.topMargin: Ui.px(6)
                            anchors.bottomMargin: Ui.px(6)
                            radius: Ui.radius - 2
                            color: Qt.alpha(roles.warning, item.current ? .12 : .07)
                            border.color: Qt.alpha(roles.warning, item.current ? .6 : .3)
                            TapHandler { onTapped: list.currentIndex = item.index }
                            ColumnLayout {
                                id: pendBox
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                anchors.margins: Ui.px(14)
                                spacing: Ui.px(8)
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: Ui.px(8)
                                    Icon { glyph: G.alert; size: Ui.small; color: roles.warning }
                                    AppText { text: item.row.left ? qsTr("Left out of the reading") : qsTr("Not found word for word"); font.pixelSize: Ui.caption + 1; font.weight: Font.DemiBold; color: roles.warning }
                                    HelpTip {
                                        body: item.row.left ? qsTr("This is in the document, next to topics of this subject, but no topic covers it. Keep it as a topic of its own, or ignore it.")
                                                            : qsTr("Claude copied this, but it isn't in the document word for word. Look at the page before keeping it.")
                                    }
                                    Item { Layout.fillWidth: true }
                                    AppText { visible: ((item.row.quotes || [])[0] || {}).page > 0; text: qsTr("page %1").arg(((item.row.quotes || [])[0] || {}).page); muted: true; font.pixelSize: Ui.caption }
                                }
                                AppText { Layout.fillWidth: true; text: item.row.name; wrapMode: Text.Wrap }
                                Row {
                                    spacing: Ui.px(8)
                                    AppButton { primary: true; glyph: G.check; text: qsTr("Keep"); onClicked: importer.settle(item.row, true) }
                                    AppButton { glyph: G.close; text: qsTr("Ignore"); onClicked: importer.settle(item.row, false) }
                                    AppButton { visible: page.view.hasPages; quiet: true; glyph: G.open; text: qsTr("See the page"); onClicked: { list.currentIndex = item.index; page.original() } }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
