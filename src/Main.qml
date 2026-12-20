import QtQuick
import QtQuick.Controls.Basic

ApplicationWindow {
    id: win
    width: 1080
    height: 675
    minimumWidth: 480
    minimumHeight: 480
    visible: true
    title: "Omastudy"
    color: roles.background

    Binding { target: Ui; property: "windowWidth"; value: win.width }
    Binding { target: Ui; property: "windowHeight"; value: win.height }

    property string page: "today"       // the tab
    property var stack: []              // what is open over it: "topic", "setup", "settings"
    property var nextRow: null          // what Space would start
    property bool showCursor: true
    property string notice              // the toast
    property bool noticeUndo: false

    readonly property string over: stack.length ? stack[stack.length - 1] : ""
    // Between the backend and the screen, so that a change elsewhere in the backend isn't one of screen.
    readonly property bool failed: !!backend.failure
    readonly property bool planned: backend.hasPlan
    readonly property string screen_: failed ? "failure" : !planned ? (over === "import" || over === "settings" ? over : "welcome") : over || page
    readonly property bool ready: screen_ !== "failure" && screen_ !== "welcome"
    readonly property var panels: [logPanel, taskPanel, swapPanel, hoursPanel, plansPanel, newPlanPanel, itemPanel, pastePanel, searchPanel, confirmPanel, shortcutsPanel, importPlanPanel, pagePanel, lessonPanel, promptPanel, notePanel, askPanel, writePanel]
    readonly property bool panelOpen: panels.some(p => p.visible)
    readonly property bool typing: activeFocusItem instanceof TextInput || activeFocusItem instanceof TextEdit
    readonly property bool onControl: !!activeFocusItem && (activeFocusItem.visualFocus === true || activeFocusItem instanceof Choice)
    // Single keys belong to the page only while nothing else wants them.
    readonly property bool free: !panelOpen && !typing && !onControl

    readonly property bool visiting: ready && (screen_ === "syllabus" || screen_ === "topic" || screen_ === "setup" || screen_ === "settings" || screen_ === "import")
    onVisitingChanged: backend.setVisiting(visiting)
    onScreen_Changed: {
        ground.forceActiveFocus()
        if (screen_ === "setup")
            setupPage.load()
        else if (screen_ === "settings")
            settingsPage.load()
        else if (screen_ === "import")
            importPage.load()
        else if (screen_ === "lessons")
            lessonsPage.load()
        else if (screen_ === "essay")
            essayPage.load()
        else if (screen_ === "notes")
            notesPage.first()
        else if (screen_ === "material")
            Qt.callLater(materialPage.load)
        else if (screen_ === "reader")
            Qt.callLater(readerPage.load)
        else if (screen_ === "today")
            todayPage.toNext()
    }

    function go(name) {
        page = name  // first: closing what is over a page would pass through it
        stack = []
    }
    function push(name) {
        if (over !== name)
            stack = stack.concat([name])
    }
    function rest() { if (!panelOpen) ground.forceActiveFocus() }
    function leave(name) { stack = stack.filter(s => s !== name) }
    function back() {
        if (screen_ === "welcome")
            return welcomePage.back()
        if (onControl || typing)
            return ground.forceActiveFocus()
        if (stack.length)
            stack = stack.slice(0, -1)
        else if (page === "syllabus" && syllabusPage.inTopics)
            syllabusPage.inTopics = false
        else if (page !== "today")
            go("today")
        else if (backend.notice.text)
            backend.dismissNotice()
    }
    function say(text) { show(text, false) }
    function show(text, undoable) {
        notice = text
        noticeUndo = undoable
        toastTimer.restart()
    }

    // --- what the keys and the buttons do
    function space() {
        if (backend.timer.active)
            return backend.timer.toggle()
        if (screen_ !== "today")
            return say(qsTr("No task under way."))
        const row = todayPage.row
        const at = row && row.row === "task" && !row.done ? row : nextRow
        const task = at ? at.task : 0
        if (task && at.kind === "essay")
            writeToday(task)
        else if (task && at.kind === "practice" && studies(at))
            openStudy(0, task)
        else if (task)
            backend.startTask(task)
        else if (backend.today.kind === "empty")
            go("syllabus")
        else if (backend.today.kind === "over")
            push("setup")
        else if (backend.today.kind === "future")
            backend.updatePlan(Object.assign({}, backend.plan, { start: backend.today.date }))
        else if (backend.today.action)
            backend.studyMore()
    }
    function openMock(task) { if (mockPage.openFor(task)) push("mock") }
    function openEssays(task) { essaysPage.task = task; push("essays") }
    function openEssay(prompt, task) {
        if (!essays.open(prompt, task))
            return
        if (task && !backend.timer.active)
            backend.startTask(task)
        push("essay")
    }
    // Today's essay: the one begun for it, or a prompt to choose.
    function writeToday(task) {
        const draft = essays.draftOf(task)
        draft ? openEssay(draft, task) : openEssays(task)
    }
    function newPrompt(part) { promptPanel.openFor(part) }
    function askFirst(run) {
        if (importer.busy || notebook.busy || library.busy)
            return say(qsTr("Claude is already busy with something else."))
        if (backend.state("essayConsent"))
            return run()
        confirmPanel.ask(qsTr("Send it to Claude?"), qsTr("What you write in essays, the prompts and the names of your topics go to Claude, through the Claude Code installed here and your own plan. It uses part of your plan's limit. The privacy settings of your Claude account apply. This is asked only once."),
                         qsTr("Send"), () => { backend.setState("essayConsent", true); run() })
    }
    function confirmRemovePrompt(row) {
        confirmPanel.ask(qsTr("Delete “%1”?").arg(row.title), qsTr("What you wrote for it and its marks go too. The time you spent stays in your history."), qsTr("Delete"), () => essays.removePrompt(row.prompt))
    }
    function openMaterial(topic) { library.open(topic); push("material") }
    function readPdf(source) { if (library.read(source)) push("reader") }
    function writeOn(mode, where, text) { writePanel.openFor(mode, where, text) }
    function cardFrom(topic, text) { notebook.open(topic); notePanel.edit({ row: "card", back: text }) }
    // Everything but the first request for a text goes straight through.
    function withClaude(run) {
        if (importer.busy || essays.busy || notebook.busy || library.busy)
            return say(qsTr("Claude is already busy with something else."))
        if (backend.state("materialConsent"))
            return run()
        confirmPanel.ask(qsTr("Send it to Claude?"), qsTr("To write or explain, the name of the topic, the passages of your sources that speak of it and, if you have any, up to five questions you got wrong go to Claude, through your own plan. A long PDF is sent in part. It uses part of your plan's limit: a whole material takes a few minutes. Attach only what you may use this way. This is asked only once."),
                         qsTr("Send"), () => { backend.setState("materialConsent", true); run() })
    }
    function askMaterial() {
        const topic = library.current.topic
        const go = () => withClaude(() => library.generate(topic, true))
        if (library.current.has)
            confirmPanel.ask(qsTr("Write it again?"), qsTr("The new text takes the place of this one. Your marks stay, and those whose passage is gone are listed apart."), qsTr("Write it again"), go)
        else
            go()
    }
    function askBatch() {
        const names = library.nextTopics().map(t => t.name)
        confirmPanel.ask(qsTr("Write the next materials?"), names.join(", ") + ".\n\n" + qsTr("One after the other, a few minutes each. If your plan reaches its limit, it stops there. Topics about a law are left out until they have a source."), qsTr("Write them"), () => withClaude(() => library.generateNext()))
    }
    function exportMaterial() {
        const path = library.exportPdf()
        if (path)
            Qt.openUrlExternally("file://" + encodeURI(path))
    }
    function confirmRemoveMaterial() {
        confirmPanel.ask(qsTr("Delete the material?"), qsTr("Its marks and notes go too. The sources and the notebook stay."), qsTr("Delete"), () => library.removeMaterial(library.current.topic))
    }
    function openNotes(topic) { notebook.open(topic); push("notes") }
    function attach(topic, mock) { notePanel.attach(topic, mock) }
    function newCard() { notePanel.edit({ row: "card" }) }
    function editNote(row) { notePanel.edit(row) }
    function askNotes() {
        if (importer.busy || essays.busy || notebook.busy || library.busy)
            return say(qsTr("Claude is already busy with something else."))
        askPanel.open()
    }
    function confirmRemoveNote(row) {
        confirmPanel.ask(qsTr("Delete “%1”?").arg(row.title.slice(0, 60)), qsTr("It leaves the notebook for good."), qsTr("Delete"), () => notebook.remove(row))
    }
    function findTopic() { searchPanel.notes = true; searchPanel.open() }
    // Once through for each task; after that Enter logs it.
    property int studied: 0
    function openStudy(topic, task) {
        if (!notebook.begin(topic))
            return say(qsTr("Nothing to go through here yet."))
        if (task && !backend.timer.active)
            backend.startTask(task)
        studyPage.task = task
        studied = task
        push("study")
    }
    function logStudy(task) { backend.timer.active && backend.timer.taskId === task ? logSession() : logPanel.openFor(backend.logForm(task), false) }
    function studies(row) {
        return row && !row.done && row.task > 0 && row.task !== studied && (row.kind === "review" || row.kind === "practice") && (!backend.timer.active || backend.timer.taskId === row.task)
               && notebook.has(row.kind === "practice" ? 0 : row.topic)
    }
    function editLesson(mode, row) { lessonPanel.openFor(mode, row) }
    function logSession() { backend.sessionTask.kind === "essay" ? writeToday(backend.timer.taskId) : backend.sessionTask.kind === "mock" ? openMock(backend.timer.taskId) : logPanel.openFor(backend.logForm(backend.timer.taskId), true) }
    function logged() {
        if (screen_ === "today")
            todayPage.toNext()
    }
    function enter() {
        if (screen_ === "today") {
            const row = todayPage.row
            if (studies(row))
                openStudy(row.kind === "practice" ? 0 : row.topic, row.task)
            else if (row && row.kind === "essay" && row.done)
                openEssays(0)
            else if (row && row.kind === "essay" && row.task && (!backend.timer.active || backend.timer.taskId === row.task))
                writeToday(row.task)
            else if (row && row.kind === "mock" && row.done)
                go("progress")
            else if (row && row.kind === "mock" && row.task && (!backend.timer.active || backend.timer.taskId === row.task))
                openMock(row.task)
            else if (row && row.done && row.task)
                logPanel.openFor(backend.logForm(row.task), false)
            else if (backend.timer.active)
                logSession()
            else if (row && row.task)
                taskPanel.openFor(row.task, 0)
        } else if (screen_ === "trail") {
            trailPage.enter()
        } else if (screen_ === "syllabus") {
            if (syllabusPage.topic)
                openTopic(syllabusPage.topic.topic)
            else
                syllabusPage.enterTopics()
        } else if (screen_ === "material") {
            materialPage.enter()
        } else if (screen_ === "notebook") {
            notebookPage.enter()
        } else if (screen_ === "notes") {
            notesPage.enter()
        } else if (screen_ === "study") {
            studyPage.enter()
        } else if (screen_ === "essays") {
            essaysPage.enter()
        } else if (screen_ === "lessons") {
            lessonsPage.enter()
        } else if (screen_ === "import") {
            importPage.enter()
        } else if (screen_ === "topic" && topicPage.session) {
            logPanel.openFor(backend.logFormForSession(topicPage.session.session), false)
        }
    }
    function openTopic(id) {
        topicPage.show(id)
        push("topic")
    }
    function openTurn(turn) { taskPanel.openFor(0, turn) }
    function openHours(date) { hoursPanel.openFor(date) }
    function openPaste() { pastePanel.open() }
    function openNewPlan() { newPlanPanel.open() }
    function editImported(mode, values) { itemPanel.openFor(mode, values.subject, values) }
    function confirmDiscardImport() {
        confirmPanel.ask(qsTr("Give up this import?"), qsTr("What was read is thrown away. The PDF itself isn't touched."), qsTr("Give up"), () => importer.discard())
    }
    function confirmOtherRole() {
        confirmPanel.ask(qsTr("Read another role?"), qsTr("What you checked here is replaced by the new reading, which uses your Claude plan again."), qsTr("Read another role"), () => importer.otherRole())
    }
    function newSubject() { itemPanel.openFor("subject", 0, {}) }
    function saveForm() {
        if (screen_ === "welcome")
            welcomePage.forward()
        else if (screen_ === "setup" && setupPage.save())
            leave("setup")
        else if (screen_ === "syllabus")
            go("today")
        else if (screen_ === "essay")
            essayPage.save()
        else if (screen_ === "mock" && mockPage.save())
            leave("mock")
        else if (screen_ === "import" && importer.step === "draft" && !importer.view.pending)
            importPlanPanel.open()
    }
    function logHere() {
        if (screen_ === "topic")
            logPanel.openFor(backend.logFormForTopic(topicPage.topic), false)
        else if (todayPage.row && (todayPage.row.kind === "mock" || todayPage.row.kind === "essay"))
            enter()
        else if (todayPage.row && todayPage.row.task)
            logPanel.openFor(backend.logForm(todayPage.row.task), todayPage.row.task === backend.timer.taskId)
    }
    function edit() {
        if (screen_ === "topic")
            itemPanel.openFor("editTopic", topicPage.topic, topicPage.view)
        else if (syllabusPage.topic)
            itemPanel.openFor("editTopic", syllabusPage.topic.topic, backend.topicView(syllabusPage.topic.topic))
        else if (syllabusPage.subject)
            itemPanel.openFor("editSubject", syllabusPage.subject.subject, syllabusPage.subject)
    }
    function removeHere() {
        if (syllabusPage.topic)
            backend.removeTopic(syllabusPage.topic.topic)
        else if (syllabusPage.subject)
            backend.removeSubject(syllabusPage.subject.subject)
    }
    function level(by) {
        if (screen_ === "topic")
            backend.changeTopicLevel(topicPage.topic, by)
        else
            syllabusPage.level(by)
    }
    function onTask(what) {
        const row = todayPage.row
        if (!row || !row.task || row.done)
            return
        if (row.task === backend.timer.taskId)
            return say(qsTr("Log or discard the current session first."))
        what(row)
    }
    function move(by) {
        ({ today: todayPage, trail: trailPage, syllabus: syllabusPage, progress: progressPage, topic: topicPage, import: importPage, lessons: lessonsPage, essays: essaysPage, essay: essayPage, notebook: notebookPage, notes: notesPage, study: studyPage, material: materialPage, reader: readerPage })[screen_]?.move(by)
    }
    function sideways(by) {
        if (screen_ === "trail")
            trailPage.open(by > 0)
        else if (screen_ === "progress")
            progressPage.move(7 * by)
        else if (screen_ === "reader")
            readerPage.turn(by)
        else if (screen_ === "syllabus")
            by > 0 ? syllabusPage.enterTopics() : syllabusPage.inTopics = false
    }
    function confirmDiscard() {
        confirmPanel.ask(qsTr("Discard this time?"), qsTr("%1 of focus won't be logged. The task stays in today.").arg(backend.durationText(Math.floor(backend.timer.focusSecs / 60))),
                         qsTr("Discard"), () => backend.discardSession())
    }
    function confirmRemovePlan(plan) {
        confirmPanel.ask(qsTr("Delete “%1”?").arg(plan.name), qsTr("Its cycles and tasks go with it. The topics and your study history stay. A backup is made first."),
                         qsTr("Delete the plan"), () => backend.removePlan(plan.id))
    }
    function confirmRestore(copy) {
        confirmPanel.ask(qsTr("Restore this backup?"), qsTr("%1. What you logged after it leaves the app; a copy of how things are now is kept.").arg(copy.label),
                         qsTr("Restore"), () => { if (backend.restoreBackup(copy.name)) go("today") })
    }

    Connections {
        target: backend
        function onToast(text, undoable) { win.show(text, undoable) }
    }
    Connections {
        target: importer
        function onToast(text) { win.show(text, false) }
        function onPageReady(image, page) { pagePanel.openFor(image, page) }
    }
    Connections { target: library; function onToast(text) { win.show(text, false) } }
    Connections { target: notebook; function onToast(text) { win.show(text, false) } }
    Connections { target: essays; function onToast(text) { win.show(text, false) } }
    Timer { id: toastTimer; interval: 6000; onTriggered: win.notice = "" }

    // --- keys. Every one also has a button or an item to click.
    component Key: Shortcut { enabled: win.ready && win.free }
    component TodayKey: Key { enabled: win.ready && win.free && win.screen_ === "today" }
    component TrailKey: Key { enabled: win.ready && win.free && win.screen_ === "trail" }
    component SyllabusKey: Key { enabled: win.ready && win.free && win.screen_ === "syllabus" }

    Key { sequence: "1"; enabled: win.planned && win.ready && win.free && win.screen_ !== "study"; onActivated: win.go("today") }
    Key { sequence: "2"; enabled: win.planned && win.ready && win.free && win.screen_ !== "study"; onActivated: win.go("trail") }
    Key { sequence: "3"; enabled: win.planned && win.ready && win.free && win.screen_ !== "study"; onActivated: win.go("syllabus") }
    Key { sequence: "4"; enabled: win.planned && win.ready && win.free && win.screen_ !== "study"; onActivated: win.go("progress") }
    Key { sequence: "5"; enabled: win.planned && win.ready && win.free; onActivated: win.go("notebook") }
    component StudyKey: Shortcut { enabled: win.ready && win.free && win.screen_ === "study" }
    StudyKey { sequence: "1"; onActivated: studyPage.rate(1) }
    StudyKey { sequence: "2"; onActivated: studyPage.rate(2) }
    StudyKey { sequence: "3"; onActivated: studyPage.rate(3) }
    StudyKey { sequence: "4"; onActivated: studyPage.rate(4) }
    Key { sequence: "Space"; onActivated: win.space() }
    Key { sequence: "Return"; onActivated: win.enter() }
    Key { sequence: "Enter"; onActivated: win.enter() }
    Key { sequence: "P"; enabled: win.planned && win.ready && win.free && !win.reads; onActivated: plansPanel.open() }
    Key { sequence: ","; onActivated: win.push("settings") }
    Key { sequence: "Up"; onActivated: win.move(-1) }
    Key { sequence: "Down"; onActivated: win.move(1) }
    Key { sequence: "Left"; onActivated: win.sideways(Qt.application.layoutDirection === Qt.RightToLeft ? 1 : -1) }
    Key { sequence: "Right"; onActivated: win.sideways(Qt.application.layoutDirection === Qt.RightToLeft ? -1 : 1) }
    Key { sequence: "?"; onActivated: shortcutsPanel.open() }
    Key { sequence: "I"; onActivated: win.push("import") }
    Key { sequence: "Ctrl+Z"; onActivated: win.screen_ === "import" ? importer.undo() : backend.undo() }
    Key { sequence: "Ctrl+Shift+Z"; onActivated: backend.redo() }
    Shortcut { sequence: "F1"; enabled: win.ready && !win.panelOpen; onActivated: shortcutsPanel.open() }
    Shortcut { sequence: "Escape"; enabled: !win.panelOpen; onActivated: win.back() }
    Shortcut { sequence: "Q"; enabled: win.free; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+Return"; enabled: !win.panelOpen && (win.screen_ === "welcome" || win.screen_ === "setup" || win.screen_ === "import" || win.screen_ === "syllabus" || win.screen_ === "mock" || win.screen_ === "essay"); onActivated: win.saveForm() }
    Shortcut { sequence: "Ctrl+Enter"; enabled: !win.panelOpen && (win.screen_ === "welcome" || win.screen_ === "setup" || win.screen_ === "import" || win.screen_ === "syllabus" || win.screen_ === "mock" || win.screen_ === "essay"); onActivated: win.saveForm() }

    TodayKey { sequence: "D"; onActivated: if (todayPage.row && todayPage.row.task) taskPanel.openFor(todayPage.row.task, 0) }
    Key { sequence: "R"; enabled: win.ready && win.free && (win.screen_ === "today" || win.screen_ === "topic"); onActivated: win.logHere() }
    TodayKey { sequence: "A"; onActivated: win.onTask(row => backend.postpone(row.task)) }
    TodayKey { sequence: "X"; onActivated: win.onTask(row => backend.skip(row.task)) }
    TodayKey { sequence: "T"; onActivated: win.onTask(row => row.kind === "review" ? win.say(qsTr("A review can only be postponed.")) : swapPanel.openFor(row.task)) }
    TodayKey { sequence: "Ctrl+R"; onActivated: backend.replanToday() }
    Key {
        sequence: "F"
        enabled: win.ready && win.free && (win.screen_ === "today" || win.screen_ === "trail")
        onActivated: {
            if (win.screen_ === "today")
                win.onTask(row => row.pinned && backend.unpinTask(row.task))
            else if (trailPage.turn)
                backend.pin(trailPage.turn.turn, 0)
        }
    }
    Key {
        sequence: "H"
        enabled: win.ready && win.free && (win.screen_ === "today" || win.screen_ === "trail")
        onActivated: win.openHours(win.screen_ === "trail" && trailPage.row ? trailPage.row.date : backend.today.date)
    }
    TrailKey { sequence: "Shift+Left"; onActivated: if (trailPage.turn) backend.pin(trailPage.turn.turn, -1) }
    TrailKey { sequence: "Shift+Right"; onActivated: if (trailPage.turn) backend.pin(trailPage.turn.turn, 1) }
    TrailKey { sequence: "M"; onActivated: backend.trailFar = !backend.trailFar }

    readonly property bool checking: ready && free && screen_ === "import" && importer.step === "draft"
    Shortcut { sequence: "U"; enabled: win.checking; onActivated: importPage.pending() }
    Shortcut { sequence: "E"; enabled: win.checking; onActivated: importPage.edit() }
    Shortcut { sequence: "N"; enabled: win.checking; onActivated: importPage.add() }
    Shortcut { sequence: "Delete"; enabled: win.checking; onActivated: importPage.remove() }
    Shortcut { sequence: "O"; enabled: win.ready && win.free && win.screen_ === "import"; onActivated: importPage.original() }

    readonly property bool levels: ready && free && (screen_ === "syllabus" || screen_ === "topic")
    Shortcut { sequence: "+"; enabled: win.levels; onActivated: win.level(1) }
    Shortcut { sequence: "="; enabled: win.levels; onActivated: win.level(1) }
    Shortcut { sequence: "-"; enabled: win.levels; onActivated: win.level(-1) }
    SyllabusKey { sequence: "N"; onActivated: syllabusPage.subject ? itemPanel.openFor("topic", syllabusPage.subject.subject, {}) : win.newSubject() }
    SyllabusKey { sequence: "Shift+N"; onActivated: win.newSubject() }
    Key { sequence: "E"; enabled: win.levels; onActivated: win.edit() }
    SyllabusKey { sequence: "Delete"; onActivated: win.removeHere() }
    SyllabusKey { sequence: "Ctrl+V"; onActivated: win.openPaste() }
    SyllabusKey { sequence: "C"; onActivated: win.push("setup") }
    SyllabusKey { sequence: "B"; onActivated: win.push("lessons") }
    Key { sequence: "S"; enabled: win.ready && win.free && win.screen_ === "progress"; onActivated: win.openMock(0) }
    Shortcut { sequence: "Ctrl+C"; enabled: win.ready && win.free && win.screen_ === "mock"; onActivated: mockPage.copy() }
    Key { sequence: "D"; enabled: win.ready && win.free && win.screen_ === "progress"; onActivated: win.openEssays(0) }
    component EssaysKey: Key { enabled: win.ready && win.free && win.screen_ === "essays" }
    EssaysKey { sequence: "M"; onActivated: essaysPage.suggest() }
    EssaysKey { sequence: "N"; onActivated: essaysPage.add() }
    EssaysKey { sequence: "Delete"; onActivated: essaysPage.remove() }
    Key { sequence: "N"; enabled: win.ready && win.free && win.screen_ === "essay"; onActivated: essayPage.again() }
    Shortcut { sequence: "Ctrl+Space"; enabled: win.ready && !win.panelOpen && win.screen_ === "essay" && backend.timer.active; onActivated: backend.timer.toggle() }
    Key { sequence: "B"; enabled: win.ready && win.free && win.screen_ === "topic"; onActivated: win.openNotes(topicPage.topic) }
    Key { sequence: "L"; enabled: win.ready && win.free && (win.screen_ === "topic" || win.screen_ === "notes"); onActivated: win.openMaterial(win.screen_ === "topic" ? topicPage.topic : notebook.current.topic) }
    Key { sequence: "M"; enabled: win.ready && win.free && win.screen_ === "notebook" && notebookPage.next > 0; onActivated: win.askBatch() }
    Key { sequence: "M"; enabled: win.ready && win.free && win.screen_ === "study" && library.has(notebook.step.topicId || 0); onActivated: win.openMaterial(notebook.step.topicId) }
    readonly property var reader: screen_ === "material" ? materialPage : readerPage
    readonly property bool reads: ready && free && (screen_ === "reader" || screen_ === "material" && materialPage.has)
    Shortcut { sequence: "D"; enabled: win.reads; onActivated: win.reader.highlight() }
    Shortcut { sequence: "A"; enabled: win.reads; onActivated: win.reader.write("note") }
    Shortcut { sequence: "E"; enabled: win.reads; onActivated: win.reader.explain() }
    Shortcut { sequence: "P"; enabled: win.reads; onActivated: win.reader.write("ask") }
    Shortcut { sequence: "F"; enabled: win.reads; onActivated: win.reader.card() }
    Shortcut { sequence: "M"; enabled: win.reads; onActivated: win.reader.listing = !win.reader.listing }
    component MaterialKey: Key { enabled: win.ready && win.free && win.screen_ === "material" }
    MaterialKey { sequence: "G"; onActivated: win.askMaterial() }
    MaterialKey { sequence: "B"; onActivated: win.withClaude(() => library.findSources()) }
    MaterialKey { sequence: "Shift+A"; onActivated: library.attach() }
    MaterialKey { sequence: "R"; enabled: win.reads && win.screen_ === "material"; onActivated: materialPage.write("report") }
    MaterialKey { sequence: "Shift+E"; enabled: win.reads && win.screen_ === "material"; onActivated: materialPage.write("block") }
    Shortcut { sequence: "Shift+O"; enabled: win.reads; onActivated: win.screen_ === "reader" ? Qt.openUrlExternally("file://" + encodeURI(library.filePath())) : win.exportMaterial() }
    Shortcut { sequence: "Ctrl++"; enabled: win.reads && win.screen_ === "reader"; onActivated: readerPage.zoom = Math.min(3, readerPage.zoom * 1.2) }
    Shortcut { sequence: "Ctrl+="; enabled: win.reads && win.screen_ === "reader"; onActivated: readerPage.zoom = Math.min(3, readerPage.zoom * 1.2) }
    Shortcut { sequence: "Ctrl+-"; enabled: win.reads && win.screen_ === "reader"; onActivated: readerPage.zoom = Math.max(.5, readerPage.zoom / 1.2) }
    component NotesKey: Key { enabled: win.ready && win.free && win.screen_ === "notes" }
    NotesKey { sequence: "N"; onActivated: win.attach(notebook.current.topic, 0) }
    NotesKey { sequence: "Shift+N"; onActivated: win.newCard() }
    NotesKey { sequence: "G"; onActivated: win.askNotes() }
    NotesKey { sequence: "V"; onActivated: notesPage.study() }
    NotesKey { sequence: "E"; onActivated: notesPage.enter() }
    NotesKey { sequence: "Delete"; onActivated: notesPage.remove() }
    component LessonKey: Key { enabled: win.ready && win.free && win.screen_ === "lessons" }
    LessonKey { sequence: "B"; onActivated: win.back() }
    LessonKey { sequence: "N"; onActivated: lessonsPage.add() }
    LessonKey { sequence: "Shift+N"; onActivated: win.editLesson("newTrack", {}) }
    LessonKey { sequence: "E"; onActivated: lessonsPage.enter() }
    LessonKey { sequence: "O"; onActivated: lessonsPage.watch() }
    LessonKey { sequence: "Delete"; onActivated: lessonsPage.remove() }
    LessonKey { sequence: "Shift+Up"; onActivated: lessonsPage.shift(-1) }
    LessonKey { sequence: "Shift+Down"; onActivated: lessonsPage.shift(1) }
    SyllabusKey { sequence: "/"; onActivated: { searchPanel.notes = false; searchPanel.open() } }
    Key { sequence: "/"; enabled: win.ready && win.free && win.screen_ === "notebook"; onActivated: win.findTopic() }

    // What the footer and the list of shortcuts say about each screen.
    readonly property var screenKeys: ({
        today: [
            { key: "D", text: qsTr("Details"), run: () => todayPage.row && todayPage.row.task && taskPanel.openFor(todayPage.row.task, 0) },
            { key: "R", text: qsTr("Log"), run: () => logHere() },
            { key: "A", text: qsTr("Postpone"), run: () => onTask(row => backend.postpone(row.task)) },
            { key: "T", text: qsTr("Swap"), run: () => onTask(row => row.kind === "review" ? say(qsTr("A review can only be postponed.")) : swapPanel.openFor(row.task)) },
            { key: "X", text: qsTr("Skip"), run: () => onTask(row => backend.skip(row.task)) },
            { key: "H", text: qsTr("Today's hours"), run: () => openHours(backend.today.date) },
            { key: "F", text: qsTr("Let go of a pinned task"), run: () => onTask(row => row.pinned && backend.unpinTask(row.task)) },
            { key: "Ctrl+R", text: qsTr("Plan today again"), run: () => backend.replanToday() }
        ],
        trail: [
            { key: "Enter", text: trailPage.row && trailPage.row.row === "turn" ? qsTr("Details") : qsTr("Open the day"), run: () => enter() },
            { key: "M", text: backend.trailFar ? qsTr("Only the next days") : qsTr("See the week"), run: () => backend.trailFar = !backend.trailFar },
            { key: "H", text: qsTr("Hours of the day"), run: () => openHours(trailPage.row ? trailPage.row.date : backend.today.date) },
            ...(trailPage.turn ? [
                { key: "Shift+←/→", text: qsTr("Move to another day"), run: () => trailPage.turn && backend.pin(trailPage.turn.turn, 1) },
                { key: "F", text: qsTr("Pin"), run: () => trailPage.turn && backend.pin(trailPage.turn.turn, 0) }] : [])
        ],
        syllabus: [
            { key: "Enter", text: qsTr("Open"), run: () => enter() },
            { key: "+ -", text: qsTr("Level"), run: () => level(1) },
            { key: "N", text: qsTr("New topic"), run: () => syllabusPage.subject ? itemPanel.openFor("topic", syllabusPage.subject.subject, {}) : newSubject() },
            { key: "I", text: qsTr("Import a PDF"), run: () => push("import") },
            { key: "Ctrl+V", text: qsTr("Paste the syllabus"), run: () => openPaste() },
            { key: "B", text: qsTr("Foundation"), run: () => push("lessons") },
            { key: "C", text: qsTr("Plan settings"), run: () => push("setup") },
            { key: "Shift+N", text: qsTr("New subject"), run: () => newSubject() },
            { key: "E", text: qsTr("Edit"), run: () => edit() },
            { key: "Del", text: qsTr("Remove"), run: () => removeHere() },
            { key: "/", text: qsTr("Find a topic"), run: () => { searchPanel.notes = false; searchPanel.open() } }
        ],
        progress: [{ key: "←/→ ↑/↓", text: qsTr("Choose a day"), run: () => progressPage.move(-1) }, { key: "S", text: qsTr("Log a mock exam"), run: () => openMock(0) }, { key: "D", text: qsTr("Essays"), run: () => openEssays(0) }],
        mock: [
            { key: "Ctrl+Enter", text: qsTr("Save"), run: () => saveForm() },
            { key: "Ctrl+C", text: qsTr("Copy the list"), run: () => mockPage.copy() },
            { key: "Tab", text: qsTr("Next field"), run: () => ground.nextItemInFocusChain().forceActiveFocus(Qt.TabFocusReason) },
            { key: "Esc", text: qsTr("Back"), run: () => back() }
        ],
        material: materialPage.has ? [
            { key: "D", text: qsTr("Highlight"), run: () => materialPage.highlight() },
            { key: "A", text: qsTr("Note"), run: () => materialPage.write("note") },
            { key: "E", text: qsTr("Explain"), run: () => materialPage.explain() },
            { key: "P", text: qsTr("Ask"), run: () => materialPage.write("ask") },
            { key: "M", text: qsTr("Marks"), run: () => materialPage.listing = !materialPage.listing },
            { key: "F", text: qsTr("New card"), run: () => materialPage.card() },
            { key: "R", text: qsTr("Report a mistake"), run: () => materialPage.write("report") },
            { key: "Shift+E", text: qsTr("Edit this passage"), run: () => materialPage.write("block") },
            { key: "Shift+O", text: qsTr("Open as a PDF"), run: () => exportMaterial() },
            { key: "G", text: qsTr("Write it again"), run: () => askMaterial() },
            { key: "Esc", text: qsTr("Back"), run: () => back() }
        ] : [
            { key: "G", text: qsTr("Write the material"), run: () => askMaterial() },
            { key: "Shift+A", text: qsTr("Attach a PDF"), run: () => library.attach() },
            { key: "B", text: qsTr("Find official ones"), run: () => withClaude(() => library.findSources()) },
            { key: "Esc", text: qsTr("Back"), run: () => back() }
        ],
        reader: [
            { key: "D", text: qsTr("Highlight"), run: () => readerPage.highlight() },
            { key: "A", text: qsTr("Note"), run: () => readerPage.write("note") },
            { key: "E", text: qsTr("Explain"), run: () => readerPage.explain() },
            { key: "P", text: qsTr("Ask"), run: () => readerPage.write("ask") },
            { key: "M", text: qsTr("Marks"), run: () => readerPage.listing = !readerPage.listing },
            { key: "F", text: qsTr("New card"), run: () => readerPage.card() },
            { key: "←/→", text: qsTr("Turn the page"), run: () => readerPage.turn(1) },
            { key: "Ctrl++/-", text: qsTr("Zoom"), run: () => readerPage.zoom = Math.min(3, readerPage.zoom * 1.2) },
            { key: "Shift+O", text: qsTr("Open in the system's reader"), run: () => Qt.openUrlExternally("file://" + encodeURI(library.filePath())) },
            { key: "Esc", text: qsTr("Back"), run: () => back() }
        ],
        notebook: [
            { key: "Enter", text: qsTr("Open"), run: () => enter() },
            { key: "/", text: qsTr("Find a topic"), run: () => findTopic() }
        ],
        notes: [
            { key: "Enter", text: qsTr("Edit"), run: () => enter() },
            { key: "N", text: qsTr("Attach questions"), run: () => attach(notebook.current.topic, 0) },
            { key: "G", text: qsTr("Ask Claude"), run: () => askNotes() },
            { key: "V", text: qsTr("Review this"), run: () => notesPage.study() },
            { key: "Shift+N", text: qsTr("New card"), run: () => newCard() },
            { key: "Del", text: qsTr("Remove"), run: () => notesPage.remove() },
            { key: "Esc", text: qsTr("Back"), run: () => back() }
        ],
        study: [
            { key: "Enter", text: qsTr("Show, or go on"), run: () => enter() },
            { key: "1 2 3 4", text: qsTr("How well you remembered"), run: () => {} },
            { key: "Space", text: qsTr("Pause or resume"), run: () => space() },
            { key: "Esc", text: qsTr("Back"), run: () => back() }
        ],
        essays: [
            { key: "Enter", text: qsTr("Open"), run: () => enter() },
            { key: "M", text: qsTr("Suggest prompts"), run: () => essaysPage.suggest() },
            { key: "N", text: qsTr("My own prompt"), run: () => essaysPage.add() },
            { key: "Del", text: qsTr("Remove"), run: () => essaysPage.remove() },
            { key: "Esc", text: qsTr("Back"), run: () => back() }
        ],
        essay: essayPage.writing ? [
            { key: "Ctrl+Enter", text: qsTr("Finish and mark"), run: () => saveForm() },
            { key: "Ctrl+Space", text: qsTr("Pause or resume"), run: () => backend.timer.toggle() },
            { key: "Esc", text: qsTr("Back"), run: () => back() }
        ] : [
            { key: "N", text: qsTr("Write it again"), run: () => essayPage.again() },
            { key: "↑/↓", text: qsTr("Read on"), run: () => essayPage.move(1) },
            { key: "Esc", text: qsTr("Back"), run: () => back() }
        ],
        lessons: [
            { key: "Enter", text: qsTr("Edit"), run: () => enter() },
            { key: "N", text: qsTr("New lesson"), run: () => lessonsPage.add() },
            { key: "O", text: qsTr("Open the link"), run: () => lessonsPage.watch() },
            { key: "Shift+N", text: qsTr("New track"), run: () => editLesson("newTrack", {}) },
            { key: "Del", text: qsTr("Remove"), run: () => lessonsPage.remove() },
            { key: "Shift+↑/↓", text: qsTr("Change the order"), run: () => lessonsPage.shift(1) },
            { key: "Esc", text: qsTr("Back"), run: () => back() }
        ],
        topic: [
            { key: "L", text: qsTr("Study material"), run: () => openMaterial(topicPage.topic) },
            { key: "B", text: qsTr("Notebook"), run: () => openNotes(topicPage.topic) },
            { key: "R", text: qsTr("Log"), run: () => logHere() },
            { key: "+ -", text: qsTr("Level"), run: () => level(1) },
            { key: "E", text: qsTr("Edit"), run: () => edit() },
            { key: "Enter", text: qsTr("Edit the session"), run: () => enter() },
            { key: "Esc", text: qsTr("Back"), run: () => back() }
        ],
        import: importer.step === "draft" ? [
            { key: "Enter", text: qsTr("Edit or keep"), run: () => enter() },
            { key: "Del", text: qsTr("Remove"), run: () => importPage.remove() },
            { key: "U", text: qsTr("Next to settle"), run: () => importPage.pending() },
            { key: "O", text: qsTr("See the page"), run: () => importPage.original() },
            { key: "Ctrl+Enter", text: qsTr("Create the plan"), run: () => saveForm() },
            { key: "N", text: qsTr("New topic"), run: () => importPage.add() },
            { key: "Ctrl+Z", text: qsTr("Undo"), run: () => importer.undo() },
            { key: "Esc", text: qsTr("Back"), run: () => back() }
        ] : [{ key: "Enter", text: qsTr("Continue"), run: () => enter() }, { key: "Esc", text: qsTr("Back"), run: () => back() }],
        setup: [{ key: "Ctrl+Enter", text: qsTr("Save"), run: () => saveForm() }, { key: "Esc", text: qsTr("Back"), run: () => back() }],
        settings: [{ key: "Tab", text: qsTr("Next field"), run: () => ground.nextItemInFocusChain().forceActiveFocus(Qt.TabFocusReason) }, { key: "Esc", text: qsTr("Back"), run: () => back() }]
    })
    readonly property var globalKeys: [
        { key: "1 2 3 4 5", text: qsTr("Change screens") },
        { key: "Space", text: qsTr("Start, pause or resume") },
        { key: "Enter", text: qsTr("In Today, log the session") },
        { key: "P", text: qsTr("Plans") },
        { key: "I", text: qsTr("Import a PDF") },
        { key: ",", text: qsTr("Settings") },
        { key: "Ctrl+Z", text: qsTr("Undo") },
        { key: "Ctrl+Shift+Z", text: qsTr("Redo") },
        { key: "Esc", text: qsTr("Back") },
        { key: "?", text: qsTr("Shortcuts") },
        { key: "Q", text: qsTr("Pause, save and quit") }
    ]

    Item {
        id: ground
        anchors.fill: parent
        focus: true
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true
        // A click on nothing in particular gives the keyboard back to the page.
        TapHandler { onTapped: if (win.typing && !win.panelOpen) ground.forceActiveFocus() }

        Item {
            id: header
            visible: win.ready
            width: parent.width
            height: visible ? Ui.px(45) : 0
            AppText {
                id: brand
                visible: Ui.wide
                anchors.left: parent.left
                anchors.leftMargin: Ui.margin
                anchors.verticalCenter: parent.verticalCenter
                text: "omastudy"
                font.bold: true
            }
            Row {
                id: tabs
                anchors.left: brand.visible ? brand.right : parent.left
                anchors.leftMargin: brand.visible ? Ui.px(24) : Ui.margin - Ui.px(12)
                height: parent.height
                visible: win.planned
                Repeater {
                    model: [{ page: "today", name: qsTr("Today") }, { page: "trail", name: qsTr("Schedule") }, { page: "syllabus", name: qsTr("Syllabus") }, { page: "progress", name: qsTr("Progress") }, { page: "notebook", name: qsTr("Notebook") }]
                    delegate: Item {
                        id: tab
                        required property var modelData
                        required property int index
                        readonly property bool on: win.page === modelData.page
                        width: inside.implicitWidth + Ui.px(24)
                        height: tabs.height
                        Accessible.role: Accessible.PageTab
                        Accessible.name: modelData.name
                        Row {
                            id: inside
                            anchors.centerIn: parent
                            spacing: Ui.px(8)
                            KeyCap { key: String(tab.index + 1); anchors.verticalCenter: parent.verticalCenter }
                            AppText { visible: !Ui.narrow || tab.on; text: tab.modelData.name; muted: !tab.on && !tabArea.containsMouse; anchors.verticalCenter: parent.verticalCenter }
                        }
                        Rectangle { visible: tab.on; anchors.bottom: parent.bottom; width: parent.width; height: 2; color: roles.accent }
                        MouseArea { id: tabArea; anchors.fill: parent; hoverEnabled: true; onClicked: win.go(tab.modelData.page) }
                    }
                }
            }
            Row {
                anchors.right: parent.right
                anchors.rightMargin: Ui.margin
                anchors.verticalCenter: parent.verticalCenter
                spacing: Ui.px(12)
                // Away from Today, the session stays in sight.
                AppText {
                    visible: backend.timer.active && win.screen_ !== "today"
                    text: (backend.timer.paused ? "❙❙ " : "▸ ") + Ui.clock(backend.timer.shownSecs)
                          + (Ui.wide ? " " + (backend.sessionTask.title || "") : "")
                    color: roles.accent
                    width: Math.min(implicitWidth, Ui.px(220))
                    Accessible.name: qsTr("Session: %1").arg(backend.sessionTask.title || "")
                    TapHandler { onTapped: win.go("today") }
                }
                AppText {
                    visible: !Ui.narrow
                    text: backend.plan.name || ""
                    width: Math.min(implicitWidth, Ui.px(Ui.wide ? 220 : 120))
                    TapHandler { onTapped: plansPanel.open() }
                }
                AppText { visible: Ui.wide; text: backend.plan.when || ""; muted: true }
            }
            Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: roles.border; z: -1 }
        }

        // One notice at a time, with its way out.
        Rectangle {
            id: banner
            anchors.top: header.bottom
            width: parent.width
            height: visible ? Math.max(words.implicitHeight, dismiss.implicitHeight) + Ui.px(14) : 0
            visible: (backend.notice.text || "") !== "" && win.screen_ !== "failure"
            color: roles.card
            AppText {
                id: words
                anchors.left: parent.left
                anchors.leftMargin: Ui.margin
                anchors.right: dismiss.left
                anchors.rightMargin: Ui.px(14)
                anchors.verticalCenter: parent.verticalCenter
                text: (backend.notice.code === "error" || backend.notice.code === "backup" ? "! " : "") + (backend.notice.text || "")
                color: backend.notice.code === "error" || backend.notice.code === "backup" ? roles.warning : roles.text
                wrapMode: Text.Wrap
                Accessible.role: Accessible.AlertMessage
            }
            AppButton {
                id: dismiss
                anchors.right: parent.right
                anchors.rightMargin: Ui.margin
                anchors.verticalCenter: parent.verticalCenter
                bare: true
                text: qsTr("Close")
                key: win.screen_ === "today" ? "Esc" : ""
                onClicked: backend.dismissNotice()
            }
        }

        Item {
            id: body
            anchors.top: banner.bottom
            anchors.bottom: footer.top
            width: parent.width
            // Kept alive rather than loaded, so each remembers where it was.
            TodayPage { id: todayPage; app: win; anchors.fill: parent; visible: win.screen_ === "today" }
            TrailPage { id: trailPage; app: win; anchors.fill: parent; visible: win.screen_ === "trail" }
            SyllabusPage { id: syllabusPage; app: win; anchors.fill: parent; visible: win.screen_ === "syllabus" }
            ProgressPage { id: progressPage; app: win; anchors.fill: parent; visible: win.screen_ === "progress" }
            TopicPage { id: topicPage; app: win; anchors.fill: parent; visible: win.screen_ === "topic" }
            PlanSetupPage { id: setupPage; app: win; anchors.fill: parent; visible: win.screen_ === "setup" }
            SettingsPage { id: settingsPage; app: win; anchors.fill: parent; visible: win.screen_ === "settings" }
            ImportPage { id: importPage; app: win; anchors.fill: parent; visible: win.screen_ === "import" }
            MockPage { id: mockPage; app: win; anchors.fill: parent; visible: win.screen_ === "mock" }
            LessonsPage { id: lessonsPage; app: win; anchors.fill: parent; visible: win.screen_ === "lessons" }
            EssaysPage { id: essaysPage; app: win; anchors.fill: parent; visible: win.screen_ === "essays" }
            EssayPage { id: essayPage; app: win; anchors.fill: parent; visible: win.screen_ === "essay" }
            NotebookPage { id: notebookPage; app: win; anchors.fill: parent; visible: win.screen_ === "notebook" }
            NotebookPage { id: notesPage; app: win; single: true; anchors.fill: parent; visible: win.screen_ === "notes" }
            StudyPage { id: studyPage; app: win; anchors.fill: parent; visible: win.screen_ === "study" }
            MaterialPage { id: materialPage; app: win; anchors.fill: parent; visible: win.screen_ === "material" }
            ReaderPage { id: readerPage; app: win; anchors.fill: parent; visible: win.screen_ === "reader"; onVisibleChanged: if (!visible && library.reading.document) library.stopReading() }
            WelcomePage { id: welcomePage; app: win; anchors.fill: parent; visible: win.screen_ === "welcome" }
            FailurePage { app: win; anchors.fill: parent; visible: win.screen_ === "failure" }
        }

        Rectangle {
            visible: win.notice !== ""
            anchors.bottom: footer.top
            anchors.bottomMargin: Ui.px(14)
            anchors.horizontalCenter: parent.horizontalCenter
            width: Math.min(parent.width - 2 * Ui.margin, line.implicitWidth + Ui.px(28))
            height: line.implicitHeight + Ui.px(16)
            color: roles.surface
            border.color: roles.control
            radius: theme.radius
            Row {
                id: line
                anchors.centerIn: parent
                spacing: Ui.px(14)
                AppText {
                    objectName: "toast"
                    text: win.notice
                    width: Math.min(implicitWidth, ground.width - 2 * Ui.margin - Ui.px(60) - (undoButton.visible ? undoButton.width : 0))
                    wrapMode: Text.Wrap
                    anchors.verticalCenter: parent.verticalCenter
                    Accessible.role: Accessible.AlertMessage
                }
                AppButton { id: undoButton; visible: win.noticeUndo && backend.canUndo; bare: true; text: qsTr("Undo"); key: "Ctrl+Z"; anchors.verticalCenter: parent.verticalCenter; onClicked: { win.notice = ""; backend.undo() } }
            }
        }

        Item {
            id: footer
            visible: win.ready && !Ui.low
            anchors.bottom: parent.bottom
            width: parent.width
            height: visible ? Ui.px(33) : 0
            Rectangle { width: parent.width; height: 1; color: roles.border }
            Row {
                anchors.left: parent.left
                anchors.leftMargin: Ui.margin
                anchors.verticalCenter: parent.verticalCenter
                spacing: Ui.px(22)
                Repeater {
                    model: (win.screenKeys[win.screen_] || []).slice(0, Ui.wide ? 5 : Ui.narrow ? 1 : 3)
                    delegate: AppButton {
                        required property var modelData
                        focusPolicy: Qt.NoFocus
                        bare: true
                        key: modelData.key
                        text: modelData.text
                        onClicked: modelData.run()
                    }
                }
                AppButton { focusPolicy: Qt.NoFocus; bare: true; key: "?"; text: qsTr("Shortcuts"); onClicked: shortcutsPanel.open() }
            }
        }
    }

    LogPanel { id: logPanel; objectName: "logPanel"; app: win }
    TaskPanel { id: taskPanel; objectName: "taskPanel"; app: win }
    SwapPanel { id: swapPanel; objectName: "swapPanel" }
    HoursPanel { id: hoursPanel; objectName: "hoursPanel" }
    PlansPanel { id: plansPanel; objectName: "plansPanel"; app: win }
    NewPlanPanel { id: newPlanPanel; objectName: "newPlanPanel"; app: win }
    ItemPanel { id: itemPanel; objectName: "itemPanel" }
    PastePanel { id: pastePanel; objectName: "pastePanel"; app: win }
    SearchPanel { id: searchPanel; objectName: "searchPanel"; app: win }
    ConfirmPanel { id: confirmPanel; objectName: "confirmPanel" }
    ImportPlanPanel { id: importPlanPanel; objectName: "importPlanPanel"; app: win }
    PagePanel { id: pagePanel; objectName: "pagePanel" }
    LessonPanel { id: lessonPanel; objectName: "lessonPanel" }
    PromptPanel { id: promptPanel; objectName: "promptPanel"; app: win }
    NotePanel { id: notePanel; objectName: "notePanel"; app: win }
    AskPanel { id: askPanel; objectName: "askPanel" }
    WritePanel { id: writePanel; objectName: "writePanel"; app: win }
    ShortcutsPanel { id: shortcutsPanel; objectName: "shortcutsPanel"; here: win.screenKeys[win.screen_] || []; everywhere: win.globalKeys }
}
