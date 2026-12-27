import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Item {
    id: page
    property var app
    property var copies: []
    function load() { copies = backend.backups() }

    // A group of settings: a card with an icon and a title.
    component Part: Card {
        id: part
        property string title
        property string glyph
        property string about
        default property alias inside: slot.data
        spacing: Ui.px(16)
        RowLayout {
            Layout.fillWidth: true
            spacing: Ui.px(12)
            Rectangle {
                visible: part.glyph !== ""
                implicitWidth: Ui.px(34)
                implicitHeight: Ui.px(34)
                radius: Ui.corner
                color: Qt.alpha(roles.accent, .12)
                Icon { anchors.centerIn: parent; glyph: part.glyph; color: roles.accent; size: Ui.base + 2 }
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: Ui.px(2)
                AppText { Layout.fillWidth: true; text: part.title; font.pixelSize: Ui.heading; font.weight: Font.DemiBold; wrapMode: Text.Wrap }
                AppText { visible: part.about !== ""; Layout.fillWidth: true; text: part.about; muted: true; small: true; wrapMode: Text.Wrap }
            }
        }
        Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Ui.line }
        ColumnLayout { id: slot; Layout.fillWidth: true; spacing: Ui.px(16) }
    }
    component Switch_: AppCheck {
        property string key
        checked: backend.settings[key]
        onToggled: { backend.set(key, checked); checked = Qt.binding(() => backend.settings[key]) }
    }
    // A setting as a row: an icon, its name with the explanation behind a
    // "?", and the number between a minus and a plus.
    component Number_: RowLayout {
        id: row
        property string label
        property string key
        property string unit: qsTr("min")
        property string help
        property string glyph
        property int step: 1
        property int low: 0
        property int high: 999
        readonly property int value: backend.settings[key] || 0
        Layout.fillWidth: true
        spacing: Ui.px(12)
        function put(v) { backend.set(key, Math.max(low, Math.min(high, v))) }
        Rectangle {
            visible: row.glyph !== ""
            implicitWidth: Ui.px(32); implicitHeight: implicitWidth; radius: Ui.corner
            color: Qt.alpha(roles.text, .06)
            Icon { anchors.centerIn: parent; glyph: row.glyph; size: Ui.base; color: roles.textMuted }
        }
        AppText { text: row.label; font.weight: Font.Medium }
        HelpTip { visible: row.help !== ""; title: row.label; body: row.help }
        Item { Layout.fillWidth: true }
        Rectangle {
            implicitWidth: stepRow.implicitWidth + Ui.px(8)
            implicitHeight: Ui.px(38)
            radius: height / 2
            color: Ui.sunken
            border.color: field.activeFocus ? roles.accent : Ui.line
            Row {
                id: stepRow
                anchors.centerIn: parent
                spacing: 0
                AppButton { quiet: true; glyph: G.minus; focusPolicy: Qt.NoFocus; enabled: row.value > row.low; Accessible.name: qsTr("Less"); onClicked: row.put(row.value - row.step); anchors.verticalCenter: parent.verticalCenter }
                TextInput {
                    id: field
                    anchors.verticalCenter: parent.verticalCenter
                    width: Ui.px(44)
                    horizontalAlignment: TextInput.AlignHCenter
                    text: row.value
                    color: roles.text
                    selectionColor: Qt.alpha(roles.accent, .4)
                    font.family: Ui.family
                    font.pixelSize: Ui.base + 1
                    font.weight: Font.DemiBold
                    font.features: { "tnum": 1 }
                    validator: IntValidator { bottom: 0; top: 999 }
                    selectByMouse: true
                    activeFocusOnTab: true
                    Accessible.name: row.label
                    onActiveFocusChanged: { if (activeFocus) selectAll(); else if (!acceptableInput) text = Qt.binding(() => row.value) }
                    onEditingFinished: { row.put(Number(text)); text = Qt.binding(() => row.value) }
                }
                AppText { anchors.verticalCenter: parent.verticalCenter; width: Ui.px(row.unit.length > 2 ? 62 : 24); text: row.unit; muted: true; font.pixelSize: Ui.caption; elide: Text.ElideRight }
                AppButton { quiet: true; glyph: G.plus; focusPolicy: Qt.NoFocus; enabled: row.value < row.high; Accessible.name: qsTr("More"); onClicked: row.put(row.value + row.step); anchors.verticalCenter: parent.verticalCenter }
            }
        }
    }
    component Note_: AppText { Layout.fillWidth: true; Layout.leftMargin: Ui.px(46); Layout.topMargin: -Ui.px(10); muted: true; small: true; wrapMode: Text.Wrap }

    component Limited: Number_ {
        id: limited
        property string about
        readonly property var limits: backend.settingLimits(key)
        low: limits.low || 0
        high: limits.high || 999
        help: about + "\n\n" + qsTr("%1 to %2, usually %3").arg(limits.low).arg(limits.high).arg(limits.standard)
    }
    readonly property bool adjusted: ["subjectsPerDay", "weakFocuses", "reviewPercent", "hardTheory", "practice", "recallPercent", "baseMinutes", "baseCounts", "finalDays", "keepGoal"]
                                         .some(key => backend.settings[key] !== backend.settingLimits(key).standard)

    Flickable {
        id: scroll
        anchors.fill: parent
        anchors.margins: Ui.margin
        anchors.bottomMargin: 0
        anchors.rightMargin: Ui.margin - gutter  // the scroll bar stays out of the column
        readonly property int gutter: Ui.px(12)
        contentHeight: column.implicitHeight + Ui.margin
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        ScrollBar.vertical: ScrollMark {}
        // Tab brings what it reaches into view.
        readonly property Item reached: Window.activeFocusItem
        onReachedChanged: {
            if (!reached || !page.visible)
                return
            for (let i = reached; i; i = i.parent)
                if (i === column) {
                    const y = reached.mapToItem(column, 0, 0).y
                    if (y < contentY)
                        contentY = Math.max(0, y - Ui.px(20))
                    else if (y + reached.height > contentY + height)
                        contentY = Math.min(contentHeight - height, y + reached.height - height + Ui.px(20))
                    return
                }
        }

        ColumnLayout {
            id: column
            x: Math.max(0, (scroll.width - scroll.gutter - width) / 2)
            width: scroll.width - scroll.gutter
            spacing: Ui.px(20)
            PageHead { eyebrow: qsTr("Preferences"); title: qsTr("Settings"); subtitle: qsTr("How the app looks, plans your days and keeps your data.") }

            Part {
                title: qsTr("Language")
                glyph: G.info
                Choice {
                    Layout.fillWidth: true
                    Layout.maximumWidth: implicitWidth
                    label: qsTr("Language")
                    options: [{ value: "system", text: qsTr("Follow the system") }, { value: "en", text: "English" }, { value: "pt-BR", text: "Português (Brasil)" }]
                    value: language.choice
                    onPicked: v => language.choose(v)
                }
            }

            Part {
                title: qsTr("Routine")
                glyph: G.calendar
                RoutineTable { Layout.fillWidth: true }
            }

            Part {
                id: profilePart
                title: qsTr("Profile")
                glyph: G.flag
                about: qsTr("Presets of the values below, for how far off the exam seems.")
                readonly property string now: backend.settings.profileNow || "custom"
                readonly property var horizon: backend.plan.horizon || null
                property int months: 4
                enabled: (backend.plan.id || 0) > 0
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Ui.px(6)
                    Choice {
                        Layout.fillWidth: true
                        label: qsTr("Profile")
                        options: [{ value: "long", text: qsTr("Long run") }, { value: "balanced", text: qsTr("Balanced") },
                                  { value: "close", text: qsTr("Close in months") }, { value: "custom", text: qsTr("Custom") }]
                        value: profilePart.now
                        onPicked: v => backend.setProfile(v, profilePart.months)
                    }
                    HelpTip {
                        title: qsTr("Profiles")
                        body: qsTr("Long run: no notice in sight, depth first; 100 minutes of theory a hard topic, 3 subjects a day, reviews up to 40% of the day.\n\nBalanced: the notice may come within a year; 85 minutes, 5 subjects a day, reviews up to 50%.\n\nClose in months: you think the exam is near but has no date. 70 minutes, 5 subjects, reviews up to 50%, and the months you choose (1 to 36) size the plan: topics go to the essential where all of it wouldn't fit, the most valuable first. Nothing is left out, and nothing of an exam starts: no final stretch, no weekly mocks. An exam date, when you set it, takes over.\n\nCustom: your own values; it shows when you change one below, and they are kept when you pick a preset.\n\nA change starts a new cycle and plans the rest of today again. What you have done and your reviews stay.")
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    visible: profilePart.now === "close" || profilePart.horizon !== null
                    spacing: Ui.px(10)
                    AppText { text: qsTr("All of it seen in"); small: true }
                    Select {
                        implicitWidth: Ui.px(140)
                        enabled: !profilePart.horizon || profilePart.horizon.state !== "exam"
                        options: [1, 2, 3, 4, 5, 6, 8, 10, 12, 18, 24, 36].map(m => ({ value: m, text: qsTr("%Ln months", "", m) }))
                        value: profilePart.months
                        onPicked: v => { profilePart.months = v; backend.setProfile("close", v) }
                    }
                    AppText {
                        Layout.fillWidth: true
                        visible: profilePart.horizon !== null
                        small: true; muted: true; wrapMode: Text.Wrap
                        text: !profilePart.horizon ? "" : qsTr("by %1").arg(profilePart.horizon.text)
                    }
                }
                AppText {
                    Layout.fillWidth: true
                    visible: text !== ""
                    small: true; wrapMode: Text.Wrap
                    color: profilePart.horizon && (profilePart.horizon.state === "short" || profilePart.horizon.state === "passed") ? roles.warning : roles.textMuted
                    text: {
                        const h = profilePart.horizon
                        if (!h)
                            return ""
                        if (h.state === "exam")
                            return qsTr("The exam date counts now, not this one.")
                        if (h.state === "passed")
                            return qsTr("This date has passed: what is left stays at the essential until you choose new months above, or another profile.")
                        if (h.state === "short")
                            return qsTr("Even with every topic at the essential, it doesn't all fit: about %Ln weeks more, or more hours a day. Nothing is left out; the end only comes later.", "", h.moreWeeks)
                        return h.essential > 0 ? qsTr("It fits, with %Ln topics at the essential.", "", h.essential) : qsTr("It fits, every topic in full.")
                    }
                }
            }

            Part {
                title: qsTr("Planning")
                glyph: G.target
                about: qsTr("The usual values are a good start.")
                Limited { label: qsTr("Subjects"); glyph: G.syllabus; key: "subjectsPerDay"; unit: qsTr("a day"); about: qsTr("How many subjects a day, reviews aside.") }
                Limited { label: qsTr("Hard subject"); glyph: G.bolt; key: "weakFocuses"; unit: qsTr("focuses"); about: qsTr("Focuses a day at most for a subject whose level is up to 2.") }
                Limited { label: qsTr("Reviews"); glyph: G.refresh; key: "reviewPercent"; unit: "%"; step: 5; about: qsTr("The most of a normal day reviews can take.") }
                Limited { label: qsTr("Theory"); glyph: G.document; key: "hardTheory"; step: 5; about: qsTr("Minutes of theory for a hard topic; half for a middling one.") }
                Limited { label: qsTr("Practice"); glyph: G.check; key: "practice"; step: 5; about: qsTr("Minutes of questions before a topic's first review.") }
                Limited { label: qsTr("Recall"); glyph: G.bulb; key: "recallPercent"; unit: "%"; about: qsTr("How much to remember at each review. More means more reviews.") }
                Limited { label: qsTr("Final stretch"); glyph: G.flag; key: "finalDays"; unit: qsTr("days"); about: qsTr("Days without new topics before the exam, at most a quarter of the plan.") }
                Limited { label: qsTr("Foundation"); glyph: G.school; key: "baseMinutes"; step: 15; unit: qsTr("min/week"); about: qsTr("Minutes of lessons a week, when you have a track.") }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Ui.px(6)
                    Switch_ { key: "baseCounts"; text: qsTr("Count the lessons as study of the syllabus") }
                    HelpTip { body: qsTr("Off, they come on top of the hours of the day and stay out of the totals. Any study keeps the streak.") }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Ui.px(6)
                    Switch_ { key: "keepGoal"; text: qsTr("Keep the final goal's reviews") }
                    HelpTip { body: qsTr("While another exam has the focus, the reviews of the final goal take only the room the other reviews leave, one focus at most on a common day, and none in the final stretch.") }
                }
                RowLayout {
                    Layout.fillWidth: true
                    AppText { Layout.fillWidth: true; text: qsTr("Change one at a time, after a week or so. For today, use Plan today again."); muted: true; font.pixelSize: Ui.caption; wrapMode: Text.Wrap }
                    AppButton { visible: page.adjusted; quiet: true; glyph: G.refresh; text: qsTr("Back to the usual values"); onClicked: backend.resetPlanning() }
                }
            }

            Part {
                title: qsTr("Pomodoro")
                glyph: G.timer
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Ui.px(20)
                    AppText { Layout.fillWidth: true; text: qsTr("Timer"); font.weight: Font.Medium }
                    Choice {
                        label: qsTr("Timer")
                        options: [{ value: true, text: qsTr("Pomodoro") }, { value: false, text: qsTr("Free") }]
                        value: backend.settings.pomodoro
                        onPicked: v => backend.set("pomodoro", v)
                    }
                }
                // One round of focuses and breaks, to scale.
                ColumnLayout {
                    visible: backend.settings.pomodoro === true
                    Layout.fillWidth: true
                    spacing: Ui.px(8)
                    readonly property int every: Math.max(1, backend.settings.longEvery || 4)
                    readonly property var blocks: {
                        const out = []
                        for (let i = 0; i < every; ++i) {
                            out.push({ kind: "focus", min: backend.settings.focus || 25 })
                            out.push({ kind: i === every - 1 ? "long" : "break", min: i === every - 1 ? (backend.settings.longBreak || 15) : (backend.settings["break"] || 5) })
                        }
                        return out
                    }
                    readonly property int total: blocks.reduce((sum, b) => sum + b.min, 0)
                    id: round
                    Row {
                        Layout.fillWidth: true
                        height: Ui.px(30)
                        spacing: Ui.px(3)
                        Repeater {
                            model: round.blocks
                            delegate: Rectangle {
                                required property var modelData
                                width: Math.max(Ui.px(6), (round.width - (round.blocks.length - 1) * Ui.px(3)) * modelData.min / round.total)
                                height: parent.height
                                radius: Ui.px(6)
                                color: modelData.kind === "focus" ? Qt.alpha(roles.accent, .75) : modelData.kind === "long" ? Qt.alpha(roles.success, .55) : Qt.alpha(roles.success, .3)
                                AppText { anchors.centerIn: parent; visible: parent.width > implicitWidth + Ui.px(8); text: parent.modelData.min; font.pixelSize: Ui.caption; font.weight: Font.DemiBold; color: parent.modelData.kind === "focus" ? roles.onAccent : roles.text }
                            }
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Ui.px(14)
                        Repeater {
                            model: [[Qt.alpha(roles.accent, .75), qsTr("Focus")], [Qt.alpha(roles.success, .3), qsTr("Break")], [Qt.alpha(roles.success, .55), qsTr("Long break")]]
                            delegate: Row {
                                required property var modelData
                                spacing: Ui.px(6)
                                Rectangle { anchors.verticalCenter: parent.verticalCenter; width: Ui.px(10); height: width; radius: 3; color: parent.modelData[0] }
                                AppText { anchors.verticalCenter: parent.verticalCenter; text: parent.modelData[1]; font.pixelSize: Ui.caption; muted: true }
                            }
                        }
                        Item { Layout.fillWidth: true }
                        AppText { text: qsTr("A round: %1 min").arg(round.total); font.pixelSize: Ui.caption; muted: true }
                    }
                }
                GridLayout {
                    Layout.fillWidth: true
                    columns: Ui.narrow ? 1 : 2
                    columnSpacing: Ui.px(28)
                    rowSpacing: Ui.px(14)
                    Number_ { label: qsTr("Focus"); glyph: G.target; key: "focus"; low: 5; high: 120; step: 5 }
                    Number_ { label: qsTr("Break"); glyph: G.coffee; key: "break"; low: 1; high: 30 }
                    Number_ { label: qsTr("Long break"); glyph: G.coffee; key: "longBreak"; low: 5; high: 60; step: 5 }
                    Number_ { label: qsTr("Long break every"); glyph: G.refresh; key: "longEvery"; unit: qsTr("focuses"); low: 2; high: 8 }
                }
                Switch_ { key: "autoBreak"; text: qsTr("Breaks start by themselves"); Layout.fillWidth: true }
                Switch_ { key: "autoFocus"; text: qsTr("Focuses start by themselves"); Layout.fillWidth: true }
            }

            Part {
                title: qsTr("Materials")
                glyph: G.materials
                AppText { Layout.fillWidth: true; text: qsTr("Folders are chosen subject by subject, in Materials. The app only reads them."); muted: true; small: true; wrapMode: Text.Wrap }
                AppButton { text: qsTr("See the materials"); onClicked: page.app.openMaterialsPage() }
            }

            Part {
                title: qsTr("AI")
                glyph: G.ai
                Switch_ { key: "codex"; text: qsTr("Use Codex when Claude's plan is over 90%, or runs out"); Layout.fillWidth: true }
                Note_ { text: qsTr("What would go to Claude then goes to OpenAI, through the Codex installed here and your ChatGPT plan. The app says when it happens. If Codex can't answer, Claude does."); muted: true; small: true; wrapMode: Text.Wrap }
            }

            Part {
                title: qsTr("Notifications")
                glyph: G.bolt
                Switch_ { key: "notifyTimer"; text: qsTr("End of each focus and break"); Layout.fillWidth: true }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Ui.px(10)
                    Switch_ { key: "notifyEvening"; text: qsTr("In the evening, even with the app closed, if you haven't studied that day, at"); Layout.maximumWidth: implicitWidth }
                    AppField {
                        implicitWidth: Ui.px(62)
                        text: backend.settings.evening
                        Accessible.name: qsTr("Evening reminder")
                        onEditingFinished: {
                            const m = Ui.minutes(text.includes(":") || text.includes("h") ? text : text + "h")
                            if (m >= 0 && m < 1440)
                                backend.set("evening", Ui.hours(m).replace("h", ":").padStart(5, "0"))
                            text = Qt.binding(() => backend.settings.evening)
                        }
                    }
                    Item { Layout.fillWidth: true }
                }
                Switch_ { key: "sound"; text: qsTr("Sound"); Layout.fillWidth: true }
                AppText { visible: !soundAvailable; Layout.fillWidth: true; text: qsTr("The sound needs pw-play and the freedesktop sound theme, which aren't installed."); color: roles.warning; small: true; wrapMode: Text.Wrap }
            }

            Part {
                title: qsTr("Backups")
                glyph: G.shield
                AppText { Layout.fillWidth: true; text: backend.timer.active ? qsTr("To restore one, log or discard the current session first.") : qsTr("One copy a day, kept for two weeks. Restoring one replaces today's data, which is copied first."); muted: true; small: true; wrapMode: Text.Wrap }
                AppText { visible: page.copies.length === 0; text: qsTr("No copies yet: the first is made on your next day."); muted: true }
                Repeater {
                    model: page.copies
                    delegate: RowLayout {
                        id: copy
                        required property var modelData
                        Layout.fillWidth: true
                        AppText { text: copy.modelData.label; Layout.fillWidth: true }
                        AppButton { text: qsTr("Restore"); enabled: !backend.timer.active; onClicked: page.app.confirmRestore(copy.modelData) }
                    }
                }
            }
        }
    }
}
