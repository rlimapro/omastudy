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
    // A label and what it means on the left, a compact number on the right.
    component Number_: GridLayout {
        id: row
        property string label
        property string key
        property string unit: qsTr("min")
        property string note
        Layout.fillWidth: true
        columns: Ui.narrow ? 1 : 2
        columnSpacing: Ui.px(20)
        rowSpacing: Ui.px(6)
        ColumnLayout {
            Layout.fillWidth: true
            spacing: Ui.px(2)
            AppText { Layout.fillWidth: true; text: row.label; font.weight: Font.Medium; wrapMode: Text.Wrap }
            AppText { Layout.fillWidth: true; text: row.unit; muted: true; small: true; wrapMode: Text.Wrap }
        }
        ColumnLayout {
            Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
            spacing: Ui.px(3)
            AppField {
                Layout.alignment: Qt.AlignRight
                implicitWidth: Ui.px(72)
                horizontalAlignment: TextInput.AlignHCenter
                text: backend.settings[row.key]
                validator: IntValidator { bottom: 0; top: 999 }
                Accessible.name: row.label
                onActiveFocusChanged: if (!activeFocus && !acceptableInput) text = Qt.binding(() => backend.settings[row.key])
                onEditingFinished: { backend.set(row.key, Number(text)); text = Qt.binding(() => backend.settings[row.key]) }
            }
            AppText { visible: text !== ""; Layout.alignment: Qt.AlignRight; text: row.note; muted: true; font.pixelSize: Ui.caption }
        }
    }
    component Note_: AppText { Layout.fillWidth: true; Layout.leftMargin: Ui.px(46); Layout.topMargin: -Ui.px(10); muted: true; small: true; wrapMode: Text.Wrap }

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
            x: Math.max(0, (scroll.width - scroll.gutter - width) / 2)
            width: Math.min(scroll.width - scroll.gutter, Ui.px(860))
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
                title: qsTr("Planning")
                glyph: G.target
                AppText { Layout.fillWidth: true; text: qsTr("The usual values are a good start. Change one at a time, after a week or so. The next days follow at once; for today, use Ctrl+R in Today."); muted: true; small: true; wrapMode: Text.Wrap }
                Limited { label: qsTr("Subjects"); key: "subjectsPerDay"; unit: qsTr("a day, reviews aside") }
                Limited { label: qsTr("Hard subject"); key: "weakFocuses"; unit: qsTr("focuses a day at most, if your level is up to 2") }
                Limited { label: qsTr("Reviews"); key: "reviewPercent"; unit: qsTr("% of a normal day at most") }
                Limited { label: qsTr("Theory"); key: "hardTheory"; unit: qsTr("min for a hard topic, half for a middling one") }
                Limited { label: qsTr("Practice"); key: "practice"; unit: qsTr("min of questions before a topic's first review") }
                Limited { label: qsTr("Recall"); key: "recallPercent"; unit: qsTr("% to remember at each review. More means more reviews") }
                Limited { label: qsTr("Foundation"); key: "baseMinutes"; unit: qsTr("min of lessons a week, when you have a track") }
                Switch_ { key: "baseCounts"; text: qsTr("Count the lessons as study of the syllabus"); Layout.fillWidth: true }
                Note_ { text: qsTr("Off, they come on top of the hours of the day and stay out of the totals. Any study keeps the streak."); muted: true; small: true; wrapMode: Text.Wrap }
                Limited { label: qsTr("Final stretch"); key: "finalDays"; unit: qsTr("days without new topics before the exam, at most a quarter of the plan") }
                Switch_ { key: "keepGoal"; text: qsTr("While another exam has the focus, keep the reviews of the final goal"); Layout.fillWidth: true }
                Note_ { text: qsTr("They take only the room the other reviews leave, one focus at most on a common day, and none in the final stretch."); muted: true; small: true; wrapMode: Text.Wrap }
                AppButton { visible: page.adjusted; text: qsTr("Back to the usual values"); onClicked: backend.resetPlanning() }
            }

            Part {
                title: qsTr("Pomodoro")
                glyph: G.clock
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
                Number_ { label: qsTr("Focus"); key: "focus" }
                Number_ { label: qsTr("Break"); key: "break" }
                Number_ { label: qsTr("Long break"); key: "longBreak" }
                Number_ { label: qsTr("Long break every"); key: "longEvery"; unit: qsTr("focuses") }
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
