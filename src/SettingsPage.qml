import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Item {
    id: page
    property var app
    property var copies: []
    function load() { copies = backend.backups() }

    // The name of a part on one side and what it holds on the other.
    component Part: GridLayout {
        id: part
        property string title
        default property alias inside: slot.data
        Layout.fillWidth: true
        columns: Ui.wide ? 2 : 1
        columnSpacing: Ui.px(28)
        rowSpacing: Ui.px(14)
        Rectangle { Layout.columnSpan: part.columns; Layout.fillWidth: true; Layout.bottomMargin: Ui.px(10); implicitHeight: 1; color: roles.border }
        AppText { text: part.title; font.bold: true; Layout.preferredWidth: Ui.wide ? Ui.px(128) : -1; Layout.alignment: Qt.AlignTop; Layout.topMargin: Ui.wide ? Ui.px(5) : 0; wrapMode: Text.Wrap }
        ColumnLayout { id: slot; Layout.fillWidth: true; spacing: Ui.px(13) }
    }
    component Switch_: AppCheck {
        property string key
        checked: backend.settings[key]
        onToggled: { backend.set(key, checked); checked = Qt.binding(() => backend.settings[key]) }
    }
    component Number_: FormRow {
        id: row
        property string key
        property string unit: qsTr("min")
        property string note
        AppField {
            implicitWidth: Ui.px(64)
            text: backend.settings[row.key]
            validator: IntValidator { bottom: 0; top: 999 }
            Accessible.name: row.label
            onActiveFocusChanged: if (!activeFocus && !acceptableInput) text = Qt.binding(() => backend.settings[row.key])
            onEditingFinished: { backend.set(row.key, Number(text)); text = Qt.binding(() => backend.settings[row.key]) }
        }
        ColumnLayout {
            spacing: 0
            Layout.fillWidth: true
            AppText { text: row.unit; muted: true; Layout.fillWidth: true; wrapMode: Text.Wrap }
            AppText { visible: text !== ""; text: row.note; muted: true; small: true; Layout.fillWidth: true }
        }
    }

    component Limited: Number_ {
        id: limited
        readonly property var limits: backend.settingLimits(key)
        note: qsTr("%1 to %2, usually %3").arg(limits.low).arg(limits.high).arg(limits.standard)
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
            width: scroll.width - scroll.gutter
            spacing: Ui.px(26)
            PageHead { title: qsTr("Settings") }

            Part {
                title: qsTr("Language")
                Choice {
                    Layout.fillWidth: true
                    label: qsTr("Language")
                    options: [{ value: "system", text: qsTr("Follow the system") }, { value: "en", text: "English" }, { value: "pt-BR", text: "Português (Brasil)" }]
                    value: language.choice
                    onPicked: v => language.choose(v)
                }
            }

            Part {
                title: qsTr("Routine")
                RoutineTable { Layout.fillWidth: true }
            }

            Part {
                title: qsTr("Planning")
                AppText { Layout.fillWidth: true; text: qsTr("The usual values are a good start. Change one at a time, after a week or so. The next days follow at once; for today, use Ctrl+R in Today."); muted: true; small: true; wrapMode: Text.Wrap }
                Limited { label: qsTr("Subjects"); key: "subjectsPerDay"; unit: qsTr("a day, reviews aside") }
                Limited { label: qsTr("Hard subject"); key: "weakFocuses"; unit: qsTr("focuses a day at most, if your level is up to 2") }
                Limited { label: qsTr("Reviews"); key: "reviewPercent"; unit: qsTr("% of a normal day at most") }
                Limited { label: qsTr("Theory"); key: "hardTheory"; unit: qsTr("min for a hard topic, half for a middling one") }
                Limited { label: qsTr("Practice"); key: "practice"; unit: qsTr("min of questions before a topic's first review") }
                Limited { label: qsTr("Recall"); key: "recallPercent"; unit: qsTr("% to remember at each review. More means more reviews") }
                Limited { label: qsTr("Foundation"); key: "baseMinutes"; unit: qsTr("min of lessons a week, when you have a track") }
                Switch_ { key: "baseCounts"; text: qsTr("Count the lessons as study of the syllabus"); Layout.fillWidth: true }
                AppText { Layout.fillWidth: true; Layout.leftMargin: Ui.px(24); text: qsTr("Off, they come on top of the hours of the day and stay out of the totals. Any study keeps the streak."); muted: true; small: true; wrapMode: Text.Wrap }
                Limited { label: qsTr("Final stretch"); key: "finalDays"; unit: qsTr("days without new topics before the exam, at most a quarter of the plan") }
                Switch_ { key: "keepGoal"; text: qsTr("While another exam has the focus, keep the reviews of the final goal"); Layout.fillWidth: true }
                AppText { Layout.fillWidth: true; Layout.leftMargin: Ui.px(24); text: qsTr("They take only the room the other reviews leave, one focus at most on a common day, and none in the final stretch."); muted: true; small: true; wrapMode: Text.Wrap }
                AppButton { visible: page.adjusted; text: qsTr("Back to the usual values"); onClicked: backend.resetPlanning() }
            }

            Part {
                title: qsTr("Pomodoro")
                FormRow {
                    label: qsTr("Timer")
                    Choice {
                        Layout.fillWidth: true
                        label: qsTr("Timer")
                        options: [{ value: true, text: qsTr("Pomodoro") }, { value: false, text: qsTr("Free") }]
                        value: backend.settings.pomodoro
                        onPicked: v => backend.set("pomodoro", v)
                    }
                }
                Number_ { label: qsTr("Focus"); key: "focus" }
                Number_ { label: qsTr("Break"); key: "break" }
                Number_ { label: qsTr("Long break"); key: "longBreak" }
                Number_ { label: qsTr("Long break every"); key: "longEvery"; unit: qsTr("focuses") }
                Switch_ { key: "autoBreak"; text: qsTr("Breaks start by themselves"); Layout.fillWidth: true }
                Switch_ { key: "autoFocus"; text: qsTr("Focuses start by themselves"); Layout.fillWidth: true }
            }

            Part {
                title: qsTr("Materials")
                AppText { Layout.fillWidth: true; text: qsTr("The folder of your courses' PDFs, one folder for each course. The app only reads it."); muted: true; small: true; wrapMode: Text.Wrap }
                FormRow {
                    label: qsTr("Folder")
                    AppField {
                        id: folderField
                        Layout.fillWidth: true
                        text: library.folder
                        Accessible.name: qsTr("Folder of materials")
                        onEditingFinished: {
                            if (text.trim() === "" || !library.setFolder(text))
                                library.setFolder("")
                            text = Qt.binding(() => library.folder)
                        }
                    }
                }
                AppText { visible: library.problem !== ""; Layout.fillWidth: true; text: library.problem; color: roles.warning; small: true; wrapMode: Text.Wrap }
                AppButton { visible: backend.hasPlan; text: qsTr("See the materials"); onClicked: page.app.push("materials") }
            }

            Part {
                title: qsTr("AI")
                Switch_ { key: "codex"; text: qsTr("Use Codex when Claude's plan is over 90%, or runs out"); Layout.fillWidth: true }
                AppText { Layout.fillWidth: true; Layout.leftMargin: Ui.px(24); text: qsTr("What would go to Claude then goes to OpenAI, through the Codex installed here and your ChatGPT plan. The app says when it happens. If Codex can't answer, Claude does."); muted: true; small: true; wrapMode: Text.Wrap }
            }

            Part {
                title: qsTr("Notifications")
                Switch_ { key: "notifyTimer"; text: qsTr("End of each focus and break"); Layout.fillWidth: true }
                Switch_ { key: "notifyStudy"; text: qsTr("Time to study, at each day's start, even with the app closed"); Layout.fillWidth: true }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Ui.px(10)
                    Switch_ { key: "notifyEvening"; text: qsTr("In the evening, if the streak is at risk, at"); Layout.maximumWidth: implicitWidth }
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
