import QtQuick
import QtQuick.Templates as T
import QtQuick.Controls.Basic

ApplicationWindow {
    id: win
    width: 1120
    height: 700
    minimumWidth: 480
    minimumHeight: 480
    visible: true
    title: "Omastudy"
    color: roles.background
    font.family: Ui.family
    font.pixelSize: Ui.base

    // The face of the app, bundled: Omarchy's own is a monospace.
    FontLoader { source: "qrc:/fonts/Inter-Regular.ttf" }
    FontLoader { source: "qrc:/fonts/Inter-Medium.ttf" }
    FontLoader { source: "qrc:/fonts/Inter-SemiBold.ttf" }
    FontLoader { source: "qrc:/fonts/Inter-Bold.ttf" }
    FontLoader { source: "qrc:/fonts/InterDisplay-SemiBold.ttf" }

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
    // The welcome may be left for later: the app opens without a plan, and
    // its screens say how to make one.
    property bool skipped: backend.state("welcomeSkipped") === true
    readonly property string screen_: failed ? "failure" : !planned && !skipped ? (over === "import" || over === "settings" || over === "materials" ? over : "welcome") : over || page
    readonly property bool ready: screen_ !== "failure" && screen_ !== "welcome"
    // What is drawn: without a plan, a screen of the plan says how to make one.
    readonly property bool bare: ready && !planned && !["settings", "import", "materials"].includes(screen_)
    readonly property string shown: bare ? "noplan" : screen_
    readonly property var panels: [logPanel, taskPanel, swapPanel, hoursPanel, plansPanel, newPlanPanel, itemPanel, pastePanel, guessPanel, searchPanel, extraPanel, confirmPanel, shortcutsPanel, importPlanPanel, comebackPanel, pagePanel, lessonPanel, promptPanel, notePanel, askPanel, filesPanel, noticePanel]
    readonly property bool panelOpen: panels.some(p => p.visible)
    readonly property bool typing: activeFocusItem instanceof TextInput || activeFocusItem instanceof TextEdit
    readonly property bool onControl: !!activeFocusItem && (activeFocusItem.visualFocus === true || activeFocusItem instanceof Choice)
    // Single keys belong to the page only while nothing else wants them.
    readonly property bool free: !panelOpen && !typing && !onControl

    readonly property bool visiting: ready && (screen_ === "syllabus" || screen_ === "topic" || screen_ === "setup" || screen_ === "settings" || screen_ === "import")
    onVisitingChanged: backend.setVisiting(visiting)
    onScreen_Changed: {
        ground.forceActiveFocus()
        if (bare)
            return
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
        else if (screen_ === "today")
            todayPage.toNext()
    }

    function skipWelcome() {
        backend.setState("welcomeSkipped", true)
        skipped = true
        go("today")
    }
    // A plan written by hand, without a notice: its details, then its syllabus.
    function writePlan() { newPlanPanel.open() }
    function makePlan() { writePlan() }
    // The notice of the exam came out: over the plan, or only its date.
    function askNotice() { noticePanel.open() }
    function importOver() {
        if (!importer.busy)
            importer.amending = true
        push("import")
    }
    function noticeOut() {
        push("setup")
        Qt.callLater(() => setupPage.noticeIsOut())
    }
    function openMaterialsPage() { if (screen_ !== "materials") push("materials") }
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
        if (screen_ === "import" && importPage.comparing)
            importPage.comparing = false
        else if (stack.length)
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
        if (bare)
            return push("import")
        // The next review of a block, not begun yet, gives way to the task picked.
        if (backend.timer.active && screen_ === "today" && todayPage.row && todayPage.row.row === "task" && !todayPage.row.done
                && backend.switchable(todayPage.row.task))
            return backend.startTask(todayPage.row.task)
        if (backend.timer.active && backend.timer.finished && (backend.sessionTask.kind || "") === "review")
            return logSession()
        if (backend.timer.active)
            return backend.timer.toggle()
        if (screen_ === "materials")
            return materialsPage.run()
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
        else if (backend.today.kind === "back")
            backend.comeBack()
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
        if (importer.busy || notebook.busy)
            return say(qsTr("Claude is already busy with something else."))
        if (backend.state("essayConsent"))
            return run()
        confirmPanel.ask(qsTr("Send it to Claude?"), qsTr("What you write in essays, the prompts and the names of your topics go to Claude, through the Claude Code installed here and your own plan. It uses part of your plan's limit. The privacy settings of your Claude account apply. This is asked only once."),
                         qsTr("Send"), () => { backend.setState("essayConsent", true); run() })
    }
    function confirmRemovePrompt(row) {
        confirmPanel.ask(qsTr("Delete “%1”?").arg(row.title), qsTr("What you wrote for it and its marks go too. The time you spent stays in your history."), qsTr("Delete"), () => essays.removePrompt(row.prompt))
    }
    function openMaterials(topic, name) { filesPanel.openFor(topic, name) }
    function materialsHere() {
        if (screen_ === "topic")
            return openMaterials(topicPage.topic, topicPage.view.name || "")
        const row = todayPage.row
        if (row && row.topic > 0)
            openMaterials(row.topic, row.title || "")
        else
            say(qsTr("This task has no topic."))
    }
    function openSettings() { if (screen_ !== "settings") push("settings") }
    function openNotes(topic) { notebook.open(topic); push("notes") }
    function attach(topic, mock) { notePanel.attach(topic, mock) }
    function newCard() { notePanel.edit({ row: "card" }) }
    function cardsFor(topic, count) { notePanel.cards(topic, count) }
    function editNote(row) { notePanel.edit(row) }
    function askNotes() {
        if (importer.busy || essays.busy || notebook.busy)
            return say(qsTr("Claude is already busy with something else."))
        askPanel.open()
    }
    function confirmRemoveNote(row) {
        confirmPanel.ask(qsTr("Delete “%1”?").arg(row.title.slice(0, 60)), qsTr("It leaves the notebook for good."), qsTr("Delete"), () => notebook.remove(row))
    }
    function openExtra() { extraPanel.open() }
    function extend(minutes) {
        if (backend.timer.extend(minutes))
            say(minutes > 0 ? qsTr("Focus +%1 min").arg(minutes) : qsTr("Focus −%1 min").arg(-minutes))
    }
    function logExtra(topic) { logPanel.openFor(backend.logFormForExtra(topic), false) }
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
        if (bare)
            return push("import")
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
    function openPlans() { plansPanel.open() }
    function openTurn(turn) { taskPanel.openFor(0, turn) }
    function openTrailReviews(row) { trailReviews.openFor(row) }
    function openHours(date) { hoursPanel.openFor(date) }
    function openPaste() { pastePanel.open() }
    function openGuess() { guessPanel.open() }
    function openNewPlan() { newPlanPanel.open() }
    function editImported(mode, values) { itemPanel.openFor(mode, values.subject, values) }
    function confirmDiscardImport() {
        confirmPanel.ask(qsTr("Give up this import?"), qsTr("What was read is thrown away. The PDF itself isn't touched."), qsTr("Give up"), () => importer.discard())
    }
    function confirmOtherRole() {
        confirmPanel.ask(qsTr("Read another role?"), qsTr("What you checked here is replaced by the new reading, which uses your Claude plan again."), qsTr("Read another role"), () => importer.otherRole())
    }
    function comparePlans(other) {
        comparePage.info = backend.comparePlans(backend.plan.id, other)
        push("compare")
    }
    function openImportPlan() { importPlanPanel.open() }
    // Asked once a day, and never over something else.
    readonly property bool asksToComeBack: ready && free && screen_ === "today" && !backend.timer.active && (backend.comeback.ask || false)
    onAsksToComeBackChanged: if (asksToComeBack) Qt.callLater(() => { if (asksToComeBack) comebackPanel.open() })
    function confirmAmend() {
        if (importer.view.chosen > 0)
            confirmPanel.ask(qsTr("Update the plan?"), importer.view.chosenText + ". " + qsTr("The cycle is built again with the changes. What you have studied stays, and Ctrl+Z undoes it."), qsTr("Update"), () => { if (importer.amend()) go("syllabus") })
    }
    function confirmReadAgain(full) {
        confirmPanel.ask(qsTr("Read it again?"), qsTr("What you checked here is replaced by the new reading, which uses your Claude plan again."), qsTr("Read it again"), () => importer.readAgain(full))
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
        else if (screen_ === "import" && importer.step === "draft" && importer.amending)
            confirmAmend()
        else if (screen_ === "import" && importer.step === "draft" && !importer.view.pending)
            importPage.create()
    }
    function openQuestionHistory(topic) { questionHistory.openFor(topic) }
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
        if (bare)
            return
        ({ today: todayPage, trail: trailPage, syllabus: syllabusPage, progress: progressPage, topic: topicPage, import: importPage, lessons: lessonsPage, materials: materialsPage, essays: essaysPage, essay: essayPage, compare: comparePage, notebook: notebookPage, notes: notesPage, study: studyPage })[screen_]?.move(by)
    }
    function sideways(by) {
        if (bare)
            return
        if (screen_ === "trail")
            trailPage.open(by > 0)
        else if (screen_ === "progress")
            progressPage.move(7 * by)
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
    Connections { target: notebook; function onToast(text) { win.show(text, false) } }
    Connections { target: essays; function onToast(text) { win.show(text, false) } }
    Connections { target: shelf; function onToast(text) { win.show(text, false) } }
    Timer { id: toastTimer; interval: 6000; onTriggered: win.notice = "" }

    // --- keys. Every one also has a button or an item to click.
    component Key: Shortcut { enabled: win.ready && win.free }
    component TodayKey: Key { enabled: win.ready && win.free && win.shown === "today" }
    component TrailKey: Key { enabled: win.ready && win.free && win.shown === "trail" }
    component SyllabusKey: Key { enabled: win.ready && win.free && win.shown === "syllabus" }

    Key { sequence: "1"; enabled: win.ready && win.free && win.shown !== "study"; onActivated: win.go("today") }
    Key { sequence: "2"; enabled: win.ready && win.free && win.shown !== "study"; onActivated: win.go("trail") }
    Key { sequence: "3"; enabled: win.ready && win.free && win.shown !== "study"; onActivated: win.go("syllabus") }
    Key { sequence: "4"; enabled: win.ready && win.free && win.shown !== "study"; onActivated: win.go("progress") }
    Key { sequence: "5"; enabled: win.ready && win.free; onActivated: win.go("notebook") }
    component StudyKey: Shortcut { enabled: win.ready && win.free && win.shown === "study" }
    StudyKey { sequence: "1"; onActivated: studyPage.rate(1) }
    StudyKey { sequence: "2"; onActivated: studyPage.rate(2) }
    StudyKey { sequence: "3"; onActivated: studyPage.rate(3) }
    StudyKey { sequence: "4"; onActivated: studyPage.rate(4) }
    Key { sequence: "Space"; onActivated: win.space() }
    Key { sequence: "Return"; onActivated: win.enter() }
    Key { sequence: "Enter"; onActivated: win.enter() }
    Key { sequence: "P"; enabled: win.planned && win.ready && win.free; onActivated: plansPanel.open() }
    Key { sequence: "6"; enabled: win.ready && win.free && win.shown !== "study"; onActivated: win.openMaterialsPage() }
    Key { sequence: "7"; enabled: win.ready && win.free && win.shown !== "study"; onActivated: win.openSettings() }
    Key { sequence: ","; onActivated: win.openSettings() }
    Key { sequence: "Up"; onActivated: win.move(-1) }
    Key { sequence: "Down"; onActivated: win.move(1) }
    Key { sequence: "Left"; onActivated: win.sideways(Qt.application.layoutDirection === Qt.RightToLeft ? 1 : -1) }
    Key { sequence: "Right"; onActivated: win.sideways(Qt.application.layoutDirection === Qt.RightToLeft ? -1 : 1) }
    Key { sequence: "?"; onActivated: shortcutsPanel.open() }
    // A notice being read, or read and waiting, is where the window goes back
    // to: coming from its notification, the start screen would offer to import
    // it again.
    readonly property bool reading: importer.step !== "idle" && importer.step !== "consent"
    onActiveChanged: if (active && ready && reading && !planned && shown !== "import") push("import")
    Connections {
        target: importer
        function onChanged() { if (!win.active && win.ready && win.reading && !win.planned && win.shown !== "import") win.push("import") }
    }
    Key { sequence: "I"; onActivated: win.push("import") }
    Key { sequence: "Ctrl+Z"; onActivated: win.shown === "import" ? importer.undo() : backend.undo() }
    Key { sequence: "Ctrl+Shift+Z"; onActivated: backend.redo() }
    Shortcut { sequence: "F1"; enabled: win.ready && !win.panelOpen; onActivated: shortcutsPanel.open() }
    Shortcut { sequence: "Escape"; enabled: !win.panelOpen; onActivated: win.back() }
    Shortcut { sequence: "Q"; enabled: win.free; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+Return"; enabled: !win.panelOpen && (win.shown === "welcome" || win.shown === "setup" || win.shown === "import" || win.shown === "syllabus" || win.shown === "mock" || win.shown === "essay"); onActivated: win.saveForm() }
    Shortcut { sequence: "Ctrl+Enter"; enabled: !win.panelOpen && (win.shown === "welcome" || win.shown === "setup" || win.shown === "import" || win.shown === "syllabus" || win.shown === "mock" || win.shown === "essay"); onActivated: win.saveForm() }

    TodayKey { sequence: "D"; onActivated: if (todayPage.row && todayPage.row.task) taskPanel.openFor(todayPage.row.task, 0) }
    Key { sequence: "R"; enabled: win.ready && win.free && (win.shown === "today" || win.shown === "topic"); onActivated: win.logHere() }
    TodayKey { sequence: "A"; onActivated: win.onTask(row => backend.postpone(row.task)) }
    TodayKey { sequence: "X"; onActivated: win.onTask(row => backend.skip(row.task)) }
    TodayKey { sequence: "T"; onActivated: win.onTask(row => row.kind === "review" ? win.say(qsTr("A review can only be postponed.")) : swapPanel.openFor(row.task)) }
    TodayKey { sequence: "Ctrl+R"; onActivated: backend.replanToday() }
    Key {
        sequence: "F"
        enabled: win.ready && win.free && (win.shown === "today" || win.shown === "trail")
        onActivated: {
            if (win.shown === "today")
                win.onTask(row => row.pinned && backend.unpinTask(row.task))
            else if (trailPage.turn)
                backend.pin(trailPage.turn.turn, 0)
        }
    }
    Key {
        sequence: "H"
        enabled: win.ready && win.free && (win.shown === "today" || win.shown === "trail")
        onActivated: win.openHours(win.shown === "trail" && trailPage.row ? trailPage.row.date : backend.today.date)
    }
    TrailKey { sequence: "Shift+Left"; onActivated: if (trailPage.turn) backend.pin(trailPage.turn.turn, -1) }
    TrailKey { sequence: "Shift+Right"; onActivated: if (trailPage.turn) backend.pin(trailPage.turn.turn, 1) }
    TrailKey { sequence: "M"; onActivated: backend.trailFar = !backend.trailFar }

    readonly property bool checking: ready && free && shown === "import" && importer.step === "draft"
    Shortcut { sequence: "U"; enabled: win.checking; onActivated: importPage.pending() }
    Shortcut { sequence: "E"; enabled: win.checking; onActivated: importPage.edit() }
    Shortcut { sequence: "N"; enabled: win.checking; onActivated: importPage.add() }
    Shortcut { sequence: "Delete"; enabled: win.checking; onActivated: importPage.remove() }
    Shortcut { sequence: "O"; enabled: win.ready && win.free && win.shown === "import"; onActivated: importPage.original() }

    readonly property bool levels: ready && free && (shown === "syllabus" || shown === "topic")
    Shortcut { sequence: "+"; enabled: win.levels; onActivated: win.level(1) }
    Shortcut { sequence: "="; enabled: win.levels; onActivated: win.level(1) }
    Shortcut { sequence: "-"; enabled: win.levels; onActivated: win.level(-1) }
    // Five more minutes for the focus under way, or five back.
    readonly property bool stretch: ready && free && shown === "today" && backend.timer.extendable
    Shortcut { sequence: "+"; enabled: win.stretch; onActivated: win.extend(5) }
    Shortcut { sequence: "="; enabled: win.stretch; onActivated: win.extend(5) }
    Shortcut { sequence: "-"; enabled: win.stretch; onActivated: win.extend(-5) }
    // Questions done apart can be logged at any time of the day, not only after it.
    TodayKey { sequence: "E"; onActivated: win.openExtra() }
    SyllabusKey { sequence: "N"; onActivated: syllabusPage.subject ? itemPanel.openFor("topic", syllabusPage.subject.subject, {}) : win.newSubject() }
    SyllabusKey { sequence: "Shift+N"; onActivated: win.newSubject() }
    Key { sequence: "E"; enabled: win.levels; onActivated: win.edit() }
    SyllabusKey { sequence: "Delete"; onActivated: win.removeHere() }
    SyllabusKey { sequence: "Ctrl+V"; onActivated: win.openPaste() }
    SyllabusKey { sequence: "A"; onActivated: win.openGuess() }
    SyllabusKey { sequence: "Shift+Up"; onActivated: syllabusPage.shift(-1) }
    SyllabusKey { sequence: "Shift+Down"; onActivated: syllabusPage.shift(1) }
    SyllabusKey { sequence: "C"; onActivated: win.push("setup") }
    SyllabusKey { sequence: "B"; onActivated: win.push("lessons") }
    Key { sequence: "S"; enabled: win.ready && win.free && win.shown === "progress"; onActivated: win.openMock(0) }
    Shortcut { sequence: "Ctrl+C"; enabled: win.ready && win.free && win.shown === "mock"; onActivated: mockPage.copy() }
    Key { sequence: "D"; enabled: win.ready && win.free && win.shown === "progress"; onActivated: win.openEssays(0) }
    Key { sequence: "C"; enabled: win.ready && win.free && win.shown === "progress"; onActivated: progressPage.openAchievements() }
    component EssaysKey: Key { enabled: win.ready && win.free && win.shown === "essays" }
    EssaysKey { sequence: "M"; onActivated: essaysPage.suggest() }
    EssaysKey { sequence: "N"; onActivated: essaysPage.add() }
    EssaysKey { sequence: "Delete"; onActivated: essaysPage.remove() }
    Key { sequence: "N"; enabled: win.ready && win.free && win.shown === "essay"; onActivated: essayPage.again() }
    Shortcut { sequence: "Ctrl+Space"; enabled: win.ready && !win.panelOpen && win.shown === "essay" && backend.timer.active; onActivated: backend.timer.toggle() }
    Key { sequence: "B"; enabled: win.ready && win.free && win.shown === "topic"; onActivated: win.openNotes(topicPage.topic) }
    Key { sequence: "H"; enabled: win.ready && win.free && win.shown === "topic"; onActivated: win.openQuestionHistory(topicPage.topic) }
    component NotesKey: Key { enabled: win.ready && win.free && win.shown === "notes" }
    NotesKey { sequence: "N"; onActivated: win.attach(notebook.current.topic, 0) }
    NotesKey { sequence: "Shift+N"; onActivated: win.newCard() }
    NotesKey { sequence: "G"; onActivated: win.askNotes() }
    NotesKey { sequence: "V"; onActivated: notesPage.study() }
    NotesKey { sequence: "E"; onActivated: notesPage.enter() }
    NotesKey { sequence: "Delete"; onActivated: notesPage.remove() }
    component LessonKey: Key { enabled: win.ready && win.free && win.shown === "lessons" }
    LessonKey { sequence: "B"; onActivated: win.back() }
    LessonKey { sequence: "N"; onActivated: lessonsPage.add() }
    LessonKey { sequence: "Shift+N"; onActivated: win.editLesson("newTrack", {}) }
    LessonKey { sequence: "E"; onActivated: lessonsPage.enter() }
    LessonKey { sequence: "O"; onActivated: lessonsPage.watch() }
    LessonKey { sequence: "Delete"; onActivated: lessonsPage.remove() }
    LessonKey { sequence: "Shift+Up"; onActivated: lessonsPage.shift(-1) }
    LessonKey { sequence: "Shift+Down"; onActivated: lessonsPage.shift(1) }
    TodayKey { sequence: "M"; onActivated: win.materialsHere() }
    SyllabusKey { sequence: "M"; onActivated: win.push("materials") }
    Key { sequence: "M"; enabled: win.ready && win.free && win.shown === "topic"; onActivated: win.materialsHere() }
    SyllabusKey { sequence: "/"; onActivated: { searchPanel.notes = false; searchPanel.open() } }
    Key { sequence: "/"; enabled: win.ready && win.free && win.shown === "notebook"; onActivated: win.findTopic() }

    // What the footer and the list of shortcuts say about each screen.
    readonly property var screenKeys: ({
        today: [
            { key: "D", text: qsTr("Details"), run: () => todayPage.row && todayPage.row.task && taskPanel.openFor(todayPage.row.task, 0) },
            { key: "R", text: qsTr("Log"), run: () => logHere() },
            { key: "A", text: qsTr("Postpone"), run: () => onTask(row => backend.postpone(row.task)) },
            { key: "T", text: qsTr("Swap"), run: () => onTask(row => row.kind === "review" ? say(qsTr("A review can only be postponed.")) : swapPanel.openFor(row.task)) },
            { key: "X", text: qsTr("Skip"), run: () => onTask(row => backend.skip(row.task)) },
            { key: "H", text: qsTr("Today's hours"), run: () => openHours(backend.today.date) },
            { key: "M", text: qsTr("Materials"), run: () => materialsHere() },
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
            { key: "Shift+↑/↓", text: qsTr("Change the order"), run: () => syllabusPage.shift(1) },
            { key: "N", text: qsTr("New topic"), run: () => syllabusPage.subject ? itemPanel.openFor("topic", syllabusPage.subject.subject, {}) : newSubject() },
            { key: "I", text: qsTr("Import a PDF"), run: () => push("import") },
            { key: "Ctrl+V", text: qsTr("Paste the syllabus"), run: () => openPaste() },
            { key: "B", text: qsTr("Foundation"), run: () => push("lessons") },
            { key: "M", text: qsTr("Materials"), run: () => push("materials") },
            { key: "C", text: qsTr("Plan settings"), run: () => push("setup") },
            { key: "Shift+N", text: qsTr("New subject"), run: () => newSubject() },
            { key: "A", text: qsTr("Subject outside the notice"), run: () => openGuess() },
            { key: "E", text: qsTr("Edit"), run: () => edit() },
            { key: "Del", text: qsTr("Remove"), run: () => removeHere() },
            { key: "/", text: qsTr("Find a topic"), run: () => { searchPanel.notes = false; searchPanel.open() } }
        ],
        progress: [{ key: "S", text: qsTr("Log a mock exam"), run: () => openMock(0) }, { key: "D", text: qsTr("Essays"), run: () => openEssays(0) }],
        mock: [
            { key: "Ctrl+Enter", text: qsTr("Save"), run: () => saveForm() },
            { key: "Ctrl+C", text: qsTr("Copy the list"), run: () => mockPage.copy() },
            { key: "Tab", text: qsTr("Next field"), run: () => ground.nextItemInFocusChain().forceActiveFocus(Qt.TabFocusReason) },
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
            { key: "B", text: qsTr("Notebook"), run: () => openNotes(topicPage.topic) },
            { key: "H", text: qsTr("Questions history"), run: () => openQuestionHistory(topicPage.topic) },
            { key: "M", text: qsTr("Materials"), run: () => materialsHere() },
            { key: "R", text: qsTr("Log"), run: () => logHere() },
            { key: "+ -", text: qsTr("Level"), run: () => level(1) },
            { key: "E", text: qsTr("Edit"), run: () => edit() },
            { key: "Enter", text: qsTr("Edit the session"), run: () => enter() },
            { key: "Esc", text: qsTr("Back"), run: () => back() }
        ],
        compare: [{ key: "↑/↓", text: qsTr("See the topics"), run: () => comparePage.move(1) }, { key: "Esc", text: qsTr("Back"), run: () => back() }],
        import: importPage.comparing ? [
            { key: "Enter", text: qsTr("Accept or leave out"), run: () => enter() },
            { key: "Ctrl+Enter", text: qsTr("Continue"), run: () => saveForm() },
            { key: "Ctrl+Z", text: qsTr("Undo"), run: () => importer.undo() },
            { key: "Esc", text: qsTr("Back"), run: () => back() }
        ] : importer.step === "draft" && importer.amending ? [
            { key: "Enter", text: qsTr("Accept or leave out"), run: () => enter() },
            { key: "O", text: qsTr("See the page"), run: () => importPage.original() },
            { key: "Ctrl+Enter", text: qsTr("Update the plan"), run: () => saveForm() },
            { key: "Ctrl+Z", text: qsTr("Undo"), run: () => importer.undo() },
            { key: "Esc", text: qsTr("Back"), run: () => back() }
        ] : importer.step === "draft" ? [
            { key: "Enter", text: qsTr("Edit or keep"), run: () => enter() },
            { key: "Del", text: qsTr("Remove"), run: () => importPage.remove() },
            { key: "U", text: qsTr("Next to settle"), run: () => importPage.pending() },
            { key: "O", text: qsTr("See the page"), run: () => importPage.original() },
            { key: "Ctrl+Enter", text: qsTr("Create the plan"), run: () => saveForm() },
            { key: "N", text: qsTr("New topic"), run: () => importPage.add() },
            { key: "Ctrl+Z", text: qsTr("Undo"), run: () => importer.undo() },
            { key: "Esc", text: qsTr("Back"), run: () => back() }
        ] : [{ key: "Enter", text: qsTr("Continue"), run: () => enter() }, { key: "Esc", text: qsTr("Back"), run: () => back() }],
        materials: [],
        noplan: [
            { key: "Enter", text: qsTr("Import the notice"), run: () => push("import") },
            { key: "6", text: qsTr("Materials"), run: () => openMaterialsPage() },
            { key: "7", text: qsTr("Settings"), run: () => openSettings() }
        ],
        setup: [{ key: "Ctrl+Enter", text: qsTr("Save"), run: () => saveForm() }, { key: "Esc", text: qsTr("Back"), run: () => back() }],
        settings: [{ key: "Tab", text: qsTr("Next field"), run: () => ground.nextItemInFocusChain().forceActiveFocus(Qt.TabFocusReason) }, { key: "Esc", text: qsTr("Back"), run: () => back() }]
    })
    readonly property var offered: ({ noplan: ["Enter", "6"], trail: ["M"], progress: ["S", "D"], notebook: ["/"], notes: ["N", "Shift+N", "G", "V"], essays: ["M", "N"], mock: ["Ctrl+C"], setup: ["Ctrl+Enter"], topic: ["B"], essay: ["Ctrl+Enter", "N"] })
    readonly property var globalKeys: [
        { key: "1 2 3 4 5 6 7", text: qsTr("Change screens") },
        { key: "Space", text: qsTr("Start, pause or resume") },
        { key: "Enter", text: qsTr("In Today, log the session") },
        { key: "+ −", text: qsTr("In Today, five minutes more or less in the focus") },
        { key: "E", text: qsTr("In Today, log questions done apart from the focuses") },
        { key: "P", text: qsTr("Plans") },
        { key: "I", text: qsTr("Import a PDF") },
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

        SideMenu {
            id: menu
            visible: win.ready
            app: win
            width: visible ? Ui.menu : 0
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom
        }

        // One notice at a time, with its way out.
        Item {
            id: banner
            anchors.top: parent.top
            anchors.left: menu.right
            anchors.right: parent.right
            height: visible ? bannerCard.height + Ui.px(16) : 0
            visible: (backend.notice.text || "") !== "" && win.shown !== "failure"
            readonly property bool alarming: backend.notice.code === "error" || backend.notice.code === "backup"
            Rectangle {
                id: bannerCard
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.leftMargin: Ui.margin
                anchors.rightMargin: Ui.margin
                y: Ui.px(14)
                height: Math.max(words.implicitHeight, dismiss.implicitHeight) + Ui.px(20)
                radius: Ui.radius
                color: Qt.tint(roles.background, Qt.alpha(banner.alarming ? roles.warning : roles.accent, .1))
                border.color: Qt.alpha(banner.alarming ? roles.warning : roles.accent, .3)
                Icon {
                    id: bannerIcon
                    anchors.left: parent.left
                    anchors.leftMargin: Ui.px(16)
                    anchors.verticalCenter: parent.verticalCenter
                    glyph: banner.alarming ? G.alert : G.info
                    color: banner.alarming ? roles.warning : roles.accent
                }
                AppText {
                    id: words
                    anchors.left: bannerIcon.right
                    anchors.leftMargin: Ui.px(12)
                    anchors.right: dismiss.left
                    anchors.rightMargin: Ui.px(14)
                    anchors.verticalCenter: parent.verticalCenter
                    text: backend.notice.text || ""
                    wrapMode: Text.Wrap
                    Accessible.role: Accessible.AlertMessage
                }
                AppButton {
                    id: dismiss
                    anchors.right: parent.right
                    anchors.rightMargin: Ui.px(10)
                    anchors.verticalCenter: parent.verticalCenter
                    quiet: true
                    glyph: G.close
                    Accessible.name: qsTr("Close")
                    onClicked: backend.dismissNotice()
                }
            }
        }

        // What the menu leaves; the page is a column in the middle of it.
        Item {
            id: pane
            anchors.left: menu.right
            anchors.right: parent.right
        }
        Item {
            id: body
            anchors.top: banner.bottom
            anchors.bottom: footer.top
            anchors.horizontalCenter: pane.horizontalCenter
            width: menu.visible ? Math.min(pane.width, Ui.measure) : pane.width
            // Kept alive rather than loaded, so each remembers where it was.
            TodayPage { id: todayPage; app: win; anchors.fill: parent; visible: win.shown === "today" }
            TrailPage { id: trailPage; app: win; anchors.fill: parent; visible: win.shown === "trail" }
            SyllabusPage { id: syllabusPage; app: win; anchors.fill: parent; visible: win.shown === "syllabus" }
            ProgressPage { id: progressPage; app: win; anchors.fill: parent; visible: win.shown === "progress" }
            TopicPage { id: topicPage; app: win; anchors.fill: parent; visible: win.shown === "topic" }
            PlanSetupPage { id: setupPage; app: win; anchors.fill: parent; visible: win.shown === "setup" }
            SettingsPage { id: settingsPage; app: win; anchors.fill: parent; visible: win.shown === "settings" }
            ComparePage { id: comparePage; app: win; anchors.fill: parent; visible: win.shown === "compare" }
            ImportPage { id: importPage; app: win; anchors.fill: parent; visible: win.shown === "import" }
            MockPage { id: mockPage; app: win; anchors.fill: parent; visible: win.shown === "mock" }
            MaterialsPage { id: materialsPage; app: win; anchors.fill: parent; visible: win.shown === "materials" }
            LessonsPage { id: lessonsPage; app: win; anchors.fill: parent; visible: win.shown === "lessons" }
            EssaysPage { id: essaysPage; app: win; anchors.fill: parent; visible: win.shown === "essays" }
            EssayPage { id: essayPage; app: win; anchors.fill: parent; visible: win.shown === "essay" }
            NotebookPage { id: notebookPage; app: win; anchors.fill: parent; visible: win.shown === "notebook" }
            NotebookPage { id: notesPage; app: win; single: true; anchors.fill: parent; visible: win.shown === "notes" }
            StudyPage { id: studyPage; app: win; anchors.fill: parent; visible: win.shown === "study" }
            NoPlanPage { id: noPlanPage; app: win; place: win.screen_; anchors.fill: parent; visible: win.shown === "noplan" }
            WelcomePage { id: welcomePage; app: win; anchors.fill: parent; visible: win.screen_ === "welcome" }
            FailurePage { app: win; anchors.fill: parent; visible: win.screen_ === "failure" }
        }

        Rectangle {
            visible: win.notice !== ""
            anchors.bottom: footer.top
            anchors.bottomMargin: Ui.px(14)
            anchors.horizontalCenter: body.horizontalCenter
            width: Math.min(body.width - 2 * Ui.margin, line.implicitWidth + Ui.px(36))
            height: line.implicitHeight + Ui.px(22)
            color: Qt.tint(roles.background, Qt.alpha(roles.text, .1))
            border.color: Ui.lineStrong
            radius: height / 2
            Row {
                id: line
                anchors.centerIn: parent
                spacing: Ui.px(14)
                AppText {
                    objectName: "toast"
                    text: win.notice
                    width: Math.min(implicitWidth, body.width - 2 * Ui.margin - Ui.px(60) - (undoButton.visible ? undoButton.width : 0))
                    wrapMode: Text.Wrap
                    anchors.verticalCenter: parent.verticalCenter
                    Accessible.role: Accessible.AlertMessage
                }
                AppButton { id: undoButton; visible: win.noticeUndo && backend.canUndo; bare: true; text: qsTr("Undo"); anchors.verticalCenter: parent.verticalCenter; onClicked: { win.notice = ""; backend.undo() } }
            }
        }

        // The screen's actions, as a small floating dock: the first few with
        // their icons, the rest behind "More".
        Item {
            id: footer
            visible: win.ready && !Ui.low && actions.length > 0
            anchors.bottom: parent.bottom
            anchors.horizontalCenter: pane.horizontalCenter
            width: body.width
            height: win.ready && !Ui.low ? Ui.px(76) : 0
            // Not what a button on the page already offers.
            // Going back comes first, as on a page you read from the left.
            readonly property var actions: { const all = (win.screenKeys[win.shown] || []).filter(k => !(win.offered[win.shown] || []).includes(k.key)); return all.filter(k => k.key === "Esc").concat(all.filter(k => k.key !== "Esc")) }
            readonly property int room: Ui.wide ? 4 : Ui.narrow ? 2 : 3
            readonly property var first: actions.length > room + 1 ? actions.slice(0, room) : actions
            readonly property var rest: actions.length > room + 1 ? actions.slice(room) : []
            function glyphFor(key) {
                return ({ "D": G.eye, "R": G.edit, "A": G.calendar, "T": G.swap, "X": G.skip, "H": G.clock, "M": G.materials, "F": G.flag,
                          "Enter": G.chevronRight, "N": G.plus, "Shift+N": G.plus, "E": G.edit, "Del": G.remove, "O": G.open, "I": G.pdf, "S": G.flag,
                          "U": G.alert, "Ctrl+Enter": G.check, "/": G.search, "Ctrl+R": G.refresh, "Ctrl+V": G.document, "B": G.school, "C": G.tune,
                          "+ -": G.balance, "Shift+↑/↓": G.swap, "Shift+←/→": G.calendar, "←/→ ↑/↓": G.calendar, "Ctrl+C": G.document, "P": G.play,
                          "Space": G.play, "L": G.link, "G": G.sparkle, "K": G.check, "Ctrl+Z": G.back, "Esc": G.back })[key] || G.chevronRight
            }
            Rectangle {
                id: dock
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom
                anchors.bottomMargin: Ui.px(20)
                width: dockRow.implicitWidth + Ui.px(12)
                height: Ui.px(44)
                radius: height / 2
                color: Qt.tint(roles.background, Qt.alpha(roles.text, .06))
                border.color: Ui.lineStrong
                Row {
                    id: dockRow
                    anchors.centerIn: parent
                    spacing: Ui.px(2)
                    Repeater {
                        model: footer.first
                        delegate: DockButton { required property var modelData; glyph: footer.glyphFor(modelData.key); text: modelData.text; onClicked: modelData.run() }
                    }
                    Rectangle { visible: footer.rest.length > 0; width: 1; height: Ui.px(22); anchors.verticalCenter: parent.verticalCenter; color: Ui.line }
                    DockButton {
                        id: moreButton
                        visible: footer.rest.length > 0
                        glyph: G.dots
                        text: qsTr("More")
                        onClicked: moreMenu.opened ? moreMenu.close() : moreMenu.open()
                        T.Popup {
                            id: moreMenu
                            y: -height - Ui.px(10)
                            x: Math.round(moreButton.width / 2 - width / 2)
                            width: Ui.px(260)
                            padding: Ui.px(6)
                            implicitHeight: moreColumn.implicitHeight + topPadding + bottomPadding
                            closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside
                            enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Ui.fast; easing.type: Easing.OutCubic } }
                            background: Rectangle { color: Qt.tint(roles.background, Qt.alpha(roles.text, .07)); border.color: Ui.lineStrong; radius: Ui.radius }
                            contentItem: Column {
                                id: moreColumn
                                Repeater {
                                    model: footer.rest
                                    delegate: Rectangle {
                                        id: entry
                                        required property var modelData
                                        width: moreColumn.width
                                        height: Ui.px(36)
                                        radius: Ui.radius - 6
                                        color: entryHover.hovered ? Ui.hover : "transparent"
                                        HoverHandler { id: entryHover; cursorShape: Qt.PointingHandCursor }
                                        TapHandler { onTapped: { moreMenu.close(); entry.modelData.run() } }
                                        Row {
                                            anchors.left: parent.left
                                            anchors.leftMargin: Ui.px(10)
                                            anchors.verticalCenter: parent.verticalCenter
                                            spacing: Ui.px(10)
                                            Icon { anchors.verticalCenter: parent.verticalCenter; glyph: footer.glyphFor(entry.modelData.key); size: Ui.base; color: roles.textMuted }
                                            AppText { anchors.verticalCenter: parent.verticalCenter; text: entry.modelData.text; small: true }
                                        }
                                        AppText { anchors.right: parent.right; anchors.rightMargin: Ui.px(10); anchors.verticalCenter: parent.verticalCenter; text: entry.modelData.key; muted: true; font.pixelSize: Ui.caption }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    component DockButton: T.AbstractButton {
        id: dockButton
        property string glyph
        focusPolicy: Qt.NoFocus
        hoverEnabled: true
        implicitHeight: Ui.px(34)
        implicitWidth: dockContent.implicitWidth + Ui.px(24)
        scale: pressed ? .96 : 1
        Behavior on scale { NumberAnimation { duration: Ui.fast } }
        background: Rectangle { radius: height / 2; color: dockButton.hovered ? Ui.hover : "transparent"; Behavior on color { ColorAnimation { duration: Ui.fast } } }
        contentItem: Item {
            Row {
                id: dockContent
                anchors.centerIn: parent
                spacing: Ui.px(7)
                Icon { anchors.verticalCenter: parent.verticalCenter; glyph: dockButton.glyph; size: Ui.base; color: dockButton.hovered ? roles.text : roles.textMuted }
                AppText { anchors.verticalCenter: parent.verticalCenter; text: dockButton.text; small: true; font.weight: Font.Medium; color: dockButton.hovered ? roles.text : roles.textMuted }
            }
        }
    }

    LogPanel { id: logPanel; objectName: "logPanel"; app: win }
    TaskPanel { id: taskPanel; objectName: "taskPanel"; app: win }
    FilesPanel { id: filesPanel; objectName: "filesPanel"; app: win }
    SwapPanel { id: swapPanel; objectName: "swapPanel" }
    HoursPanel { id: hoursPanel; objectName: "hoursPanel" }
    PlansPanel { id: plansPanel; objectName: "plansPanel"; app: win }
    NewPlanPanel { id: newPlanPanel; objectName: "newPlanPanel"; app: win }
    // New achievements, in the corner: those earned while away when the
    // window opens, the others as they come.
    AchievementToast {
        id: achievementToast
        objectName: "achievementToast"
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: Ui.px(24)
        z: 100
    }
    Component.onCompleted: achievementToast.push(backend.newAchievements())
    Connections {
        target: backend
        function onChanged() { achievementToast.push(backend.newAchievements()) }
    }
    NoticePanel { id: noticePanel; objectName: "noticePanel"; app: win }
    ItemPanel { id: itemPanel; objectName: "itemPanel" }
    PastePanel { id: pastePanel; objectName: "pastePanel"; app: win }
    GuessPanel { id: guessPanel; objectName: "guessPanel"; app: win }
    SearchPanel { id: searchPanel; objectName: "searchPanel"; app: win }
    ExtraPanel { id: extraPanel; objectName: "extraPanel"; app: win }
    ConfirmPanel { id: confirmPanel; objectName: "confirmPanel" }
    ImportPlanPanel { id: importPlanPanel; objectName: "importPlanPanel"; app: win }
    ComebackPanel { id: comebackPanel; objectName: "comebackPanel" }
    PagePanel { id: pagePanel; objectName: "pagePanel" }
    LessonPanel { id: lessonPanel; objectName: "lessonPanel" }
    PromptPanel { id: promptPanel; objectName: "promptPanel"; app: win }
    NotePanel { id: notePanel; objectName: "notePanel"; app: win }
    AskPanel { id: askPanel; objectName: "askPanel" }
    QuestionHistoryPanel { id: questionHistory; objectName: "questionHistory" }
    TrailReviewsPanel { id: trailReviews; objectName: "trailReviews"; app: win }
    ShortcutsPanel { id: shortcutsPanel; objectName: "shortcutsPanel"; here: win.screenKeys[win.shown] || []; everywhere: win.globalKeys }
}
