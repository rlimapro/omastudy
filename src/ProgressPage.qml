import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Item {
    id: page
    function openAchievements() { achievements.open() }
    property var app
    property string day: backend.today.date || ""
    readonly property var cells: backend.progress.cells || []
    readonly property int weeks: Ui.narrow ? 16 : 26

    function move(by) {
        const at = cells.findIndex(c => c.date === day), to = at + by
        if (to >= (52 - weeks) * 7 && to < cells.length && cells[to].level >= 0)
            day = cells[to].date
    }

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

        ColumnLayout {
            id: column
            width: scroll.width - scroll.gutter
            spacing: Ui.px(18)

            AchievementsPanel { id: achievements }
            PageHead {
                eyebrow: qsTr("Your streak and numbers")
                title: qsTr("Progress")
                AppButton { glyph: G.flag; text: qsTr("Log a mock exam"); key: "S"; onClicked: page.app.openMock(0) }
                AppButton { glyph: G.edit; text: qsTr("Essays"); key: "D"; onClicked: page.app.openEssays(0) }
                AppButton { objectName: "achievementsButton"; glyph: G.trophy; text: qsTr("Achievements · %1").arg(backend.progress.achievedShort || ""); key: "C"; onClicked: page.openAchievements() }
            }

            // The streak, Duolingo-style: the flame, the week, the freezes.
            Card {
                id: streak
                readonly property var p: backend.progress
                readonly property bool lit: !!p.litToday
                readonly property color flame: "#ff9632"
                readonly property color ice: "#6cc4ff"
                readonly property int days: p.streakDays || 0
                readonly property int goal: p.streakGoal || 15
                readonly property int next: p.nextMilestone || 0
                padding: Ui.px(24)
                spacing: Ui.px(20)
                color: lit ? Qt.tint(Ui.raised, Qt.alpha(flame, .07)) : Ui.raised
                border.color: lit ? Qt.alpha(flame, .28) : Ui.line

                GridLayout {
                    Layout.fillWidth: true
                    columns: Ui.wide ? 2 : 1
                    columnSpacing: Ui.px(36)
                    rowSpacing: Ui.px(20)
                    RowLayout {
                        Layout.alignment: Qt.AlignTop
                        spacing: Ui.px(16)
                        Rectangle {
                            implicitWidth: Ui.px(76)
                            implicitHeight: Ui.px(76)
                            radius: width / 2
                            color: Qt.alpha(streak.lit ? streak.flame : roles.text, streak.lit ? .16 : .06)
                            Icon {
                                anchors.centerIn: parent
                                glyph: G.fire
                                size: Ui.px(42)
                                color: streak.lit ? streak.flame : roles.textMuted
                                SequentialAnimation on scale {
                                    running: streak.lit && streak.visible
                                    loops: Animation.Infinite
                                    NumberAnimation { to: 1.06; duration: 1100; easing.type: Easing.InOutSine }
                                    NumberAnimation { to: 1; duration: 1100; easing.type: Easing.InOutSine }
                                }
                            }
                        }
                        ColumnLayout {
                            spacing: 0
                            AppText {
                                text: streak.days
                                font.family: Ui.displayFamily
                                font.pixelSize: Ui.display
                                font.weight: Font.Bold
                                font.letterSpacing: -1
                                color: streak.lit ? streak.flame : roles.text
                            }
                            AppText { text: qsTr("%Ln day streak", "", streak.days); font.weight: Font.DemiBold }
                            AppText { Layout.topMargin: Ui.px(2); text: qsTr("Best: %1").arg(streak.p.best || ""); muted: true; small: true }
                        }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignVCenter
                        spacing: Ui.px(18)
                        ProgressWeek { Layout.fillWidth: true; cell: Ui.px(34) }
                        Meter {
                            name: streak.lit ? qsTr("Done for today") : qsTr("Today: %1 of %2 min to keep the flame").arg(streak.p.todayMinutes || 0).arg(streak.goal)
                            detail: qsTr("%1 of %2 min").arg(streak.p.todayMinutes || 0).arg(streak.goal)
                            share: (streak.p.todayMinutes || 0) / streak.goal
                            ink: streak.flame
                        }
                    }
                }
                Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Ui.line }
                GridLayout {
                    Layout.fillWidth: true
                    columns: Ui.narrow ? 1 : 2
                    columnSpacing: Ui.px(36)
                    rowSpacing: Ui.px(16)
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        Layout.alignment: Qt.AlignTop
                        spacing: Ui.px(12)
                        Row {
                            Layout.alignment: Qt.AlignTop
                            spacing: Ui.px(2)
                            Repeater {
                                model: streak.p.mostFreezes || 2
                                Icon { required property int index; glyph: G.freeze; size: Ui.px(22); color: index < (streak.p.freezes || 0) ? streak.ice : Qt.alpha(roles.text, .15) }
                            }
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: Ui.px(3)
                            RowLayout {
                                spacing: Ui.px(6)
                                AppText { text: qsTr("%1 of %2 freezes").arg(streak.p.freezes || 0).arg(streak.p.mostFreezes || 2); font.weight: Font.DemiBold }
                                HelpTip { title: qsTr("Freezes"); body: qsTr("Every 7 days in a row earns a freeze, up to 2; a missed day spends one instead of your streak.") }
                            }
                        }
                    }
                    // The next milestone: a trophy, how far, and the stretch from the
                    // last one reached to it.
                    RowLayout {
                        id: goal
                        readonly property var marks: [0, 3, 7, 14, 30, 50, 100, 150, 200, 365, 500, 1000]
                        readonly property int last: Math.max(...marks.filter(m => m <= streak.days))
                        readonly property int remaining: Math.max(0, streak.next - streak.days)
                        visible: streak.next > 0
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        Layout.alignment: Qt.AlignTop
                        spacing: Ui.px(14)
                        Rectangle {
                            Layout.alignment: Qt.AlignTop
                            implicitWidth: Ui.px(44)
                            implicitHeight: Ui.px(44)
                            radius: Ui.radius
                            color: Qt.alpha(roles.warning, .14)
                            Icon { anchors.centerIn: parent; glyph: G.trophy; size: Ui.px(22); color: roles.warning }
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            spacing: Ui.px(6)
                            AppText { Layout.fillWidth: true; text: qsTr("Next milestone").toUpperCase(); font.pixelSize: Ui.caption; font.weight: Font.DemiBold; font.letterSpacing: Ui.px(1); muted: true; elide: Text.ElideRight }
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: Ui.px(8)
                                AppText { text: qsTr("%Ln days", "", streak.next); font.weight: Font.Bold; font.pixelSize: Ui.base + 3 }
                                AppText { Layout.fillWidth: true; Layout.alignment: Qt.AlignBaseline; elide: Text.ElideRight; text: goal.remaining === 1 ? qsTr("tomorrow, if you study") : qsTr("%Ln to go", "", goal.remaining); muted: true; small: true }
                            }
                            // From the last milestone to the next, with today's place on it.
                            Item {
                                Layout.fillWidth: true
                                implicitHeight: Ui.px(8)
                                Rectangle { anchors.fill: parent; radius: height / 2; color: Qt.alpha(roles.warning, .15) }
                                Rectangle {
                                    width: parent.width * Math.min(1, (streak.days - goal.last) / Math.max(1, streak.next - goal.last))
                                    height: parent.height
                                    radius: height / 2
                                    color: roles.warning
                                    Behavior on width { NumberAnimation { duration: Ui.calm; easing.type: Easing.OutCubic } }
                                }
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                AppText { text: goal.last; font.pixelSize: Ui.caption; muted: true }
                                Item { Layout.fillWidth: true }
                                AppText { text: streak.next; font.pixelSize: Ui.caption; muted: true }
                            }
                        }
                    }
                }
            }

            // The days on one side, what they add up to on the other.
            Card {
                padding: Ui.px(24)
                spacing: Ui.px(16)
                SectionHead { title: qsTr("Study days"); detail: qsTr("last %Ln weeks", "", page.weeks) }
            GridLayout {

                Layout.fillWidth: true
                columns: Ui.wide ? 2 : 1
                columnSpacing: Ui.px(44)
                rowSpacing: Ui.px(26)
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: Ui.px(10)
                    Item {
                        id: map
                        readonly property real step: width / page.weeks
                        readonly property real box: Math.min(step - Ui.px(4), Ui.px(15))
                        Layout.fillWidth: true
                        implicitHeight: Ui.px(20) + 7 * (box + Ui.px(4))
                        Repeater {
                            model: (backend.progress.months || []).slice(52 - page.weeks)
                            delegate: AppText {
                                required property string modelData
                                required property int index
                                x: index * (map.box + Ui.px(4))
                                text: modelData
                                elide: Text.ElideNone
                                muted: true
                                small: true
                            }
                        }
                        Repeater {
                            model: page.cells.slice((52 - page.weeks) * 7)
                            delegate: Rectangle {
                                id: cell
                                required property var modelData
                                required property int index
                                readonly property bool picked: modelData.date === page.day
                                x: Math.floor(index / 7) * (map.box + Ui.px(4))
                                y: Ui.px(20) + index % 7 * (map.box + Ui.px(4))
                                width: map.box
                                height: map.box
                                radius: Ui.px(3)
                                color: modelData.level < 0 ? "transparent" : roles.heat[modelData.level]
                                border.width: picked ? 2 : modelData.level < 0 ? 1 : 0
                                border.color: picked ? roles.text : roles.border
                                TapHandler { enabled: cell.modelData.level >= 0; onTapped: page.day = cell.modelData.date }
                            }
                        }
                    }

                    AppText {
                        Layout.fillWidth: true
                        text: {
                            backend.progress // asks again when the numbers change
                            return backend.progress.empty ? qsTr("The chart starts on your first day of study.") : page.day ? backend.activityOn(page.day).text : ""
                        }
                        muted: true
                        small: true
                        wrapMode: Text.Wrap
                    }
                }
                GridLayout {
                    Layout.alignment: Qt.AlignTop
                    Layout.topMargin: Ui.wide ? Ui.px(20) : 0
                    columns: Ui.wide || Ui.narrow ? 2 : 4
                    columnSpacing: Ui.px(32)
                    rowSpacing: Ui.px(24)
                    Repeater {
                        model: [{ value: backend.progress.hours, name: qsTr("of focus") }, { value: backend.progress.questions, name: qsTr("questions") },
                                { value: backend.progress.streak, name: qsTr("current streak") }, { value: backend.progress.best, name: qsTr("longest streak") }]
                        delegate: Column {
                            id: figure
                            required property var modelData
                            spacing: Ui.px(3)
                            AppText { text: figure.modelData.value || ""; font.family: Ui.displayFamily; font.weight: Font.DemiBold; font.pixelSize: Math.round(Ui.unit * 2) }
                            AppText { text: figure.modelData.name; muted: true; small: true }
                        }
                    }
                }
            }

            }

            GridLayout {
                Layout.fillWidth: true
                columns: Ui.wide ? 2 : 1
                columnSpacing: Ui.px(18)
                rowSpacing: Ui.px(18)
                uniformCellWidths: Ui.wide

                // The syllabus: what has been seen, and when all of it will be.
                Card {
                    id: covered
                    readonly property var info: backend.progress.syllabus || ({})
                    visible: (info.total || 0) > 0
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: Ui.px(12)
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Ui.px(6)
                        AppText { text: qsTr("Syllabus seen"); font.weight: Font.DemiBold; font.pixelSize: Ui.base + 1 }
                        HelpTip { body: qsTr("Topics studied at least once, out of all the topics of the plan, and the date all of them will have been, at the pace of new topics of the last four weeks.") }
                        Item { Layout.fillWidth: true }
                    }
                    RowLayout {
                        spacing: Ui.px(8)
                        AppText { text: Math.round(100 * (covered.info.share || 0)) + "%"; font.family: Ui.displayFamily; font.pixelSize: Ui.display; font.weight: Font.Bold; font.letterSpacing: -1 }
                        AppText { Layout.alignment: Qt.AlignBaseline; text: qsTr("%1 of %2 topics").arg(covered.info.seen || 0).arg(covered.info.total || 0); muted: true }
                    }
                    Row {
                        Layout.fillWidth: true
                        height: Ui.px(10)
                        spacing: 2
                        Repeater {
                            model: [["mastered", roles.success], ["reviewing", roles.accent], ["studying", "#e0a458"], ["new", Qt.alpha(roles.text, .12)]]
                            delegate: Rectangle {
                                required property var modelData
                                visible: (covered.info[modelData[0]] || 0) > 0
                                width: covered.info.total ? (parent.width - 6) * (covered.info[modelData[0]] || 0) / covered.info.total : 0
                                height: parent.height
                                radius: height / 2
                                color: modelData[1]
                            }
                        }
                    }
                    Flow {
                        Layout.fillWidth: true
                        spacing: Ui.px(14)
                        Repeater {
                            model: [["mastered", roles.success, qsTr("mastered")], ["reviewing", roles.accent, qsTr("in review")], ["studying", "#e0a458", qsTr("studying")], ["new", Qt.alpha(roles.text, .25), qsTr("not seen")]]
                            delegate: Row {
                                required property var modelData
                                spacing: Ui.px(6)
                                Rectangle { anchors.verticalCenter: parent.verticalCenter; width: Ui.px(8); height: width; radius: width / 2; color: parent.modelData[1] }
                                AppText { anchors.verticalCenter: parent.verticalCenter; text: (covered.info[parent.modelData[0]] || 0) + " " + parent.modelData[2]; font.pixelSize: Ui.caption; muted: true }
                            }
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Ui.px(8)
                        Icon { Layout.alignment: Qt.AlignTop; glyph: covered.info.late ? G.alert : G.calendar; size: Ui.base; color: covered.info.late ? roles.warning : roles.textMuted }
                        AppText { Layout.fillWidth: true; text: covered.info.pace || ""; color: covered.info.late ? roles.warning : roles.textMuted; small: true; wrapMode: Text.Wrap }
                    }
                    // Subjects only likely to come, apart from the syllabus.
                    RowLayout {
                        visible: (covered.info.likely || 0) > 0
                        Layout.fillWidth: true
                        spacing: Ui.px(8)
                        GuessMark { kind: "medium"; compact: true }
                        AppText { objectName: "likelySeen"; Layout.fillWidth: true; text: qsTr("Likely subjects: %1 of %2 topics seen, apart from the count above.").arg(covered.info.likelySeen || 0).arg(covered.info.likely || 0); muted: true; small: true; wrapMode: Text.Wrap }
                    }
                }
                // Hours by week, against the plan, and how much of it was kept.
                Card {
                    id: weekly
                    readonly property var weeks: backend.progress.weeks || []
                    readonly property var kept: backend.progress.kept || ({})
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: Ui.px(12)
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Ui.px(6)
                        AppText { text: qsTr("Hours by week"); font.weight: Font.DemiBold; font.pixelSize: Ui.base + 1 }
                        HelpTip { body: qsTr("The filled bar is what you studied in the focuses, and its faded top the extra questions; the outline behind it, what the plan had for the week. Below, the share of the last 30 days' plan you kept.") }
                        Item { Layout.fillWidth: true }
                        AppText { visible: (weekly.kept.text || "") !== ""; text: Math.round(100 * (weekly.kept.share || 0)) + "% " + qsTr("kept"); font.weight: Font.DemiBold; color: (weekly.kept.share || 0) >= .8 ? roles.success : (weekly.kept.share || 0) >= .5 ? roles.accent : roles.warning }
                    }
                    RowLayout {
                        id: bars
                        Layout.fillWidth: true
                        Layout.preferredHeight: Ui.px(110)
                        spacing: Ui.px(8)
                        Repeater {
                            model: weekly.weeks
                            delegate: Column {
                                id: bar
                                required property var modelData
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                Layout.preferredWidth: 1
                                spacing: Ui.px(5)
                                Item {
                                    width: parent.width
                                    height: bars.height - Ui.px(20)
                                    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: Math.max(2, parent.height * bar.modelData.plannedShare); radius: Ui.px(5); color: "transparent"; border.color: Qt.alpha(roles.text, .18) }
                                    HoverHandler { id: barHover }
                                    readonly property real doneHeight: Math.max(bar.modelData.done ? Ui.px(4) : 0, height * bar.modelData.doneShare)
                                    readonly property real extraHeight: bar.modelData.extra ? Math.max(Ui.px(4), height * (bar.modelData.extraShare || 0)) : 0
                                    // Extra questions sit on top, lighter: studied, but not planned.
                                    Rectangle {
                                        visible: parent.extraHeight > 0
                                        anchors.bottom: parent.bottom
                                        anchors.bottomMargin: Math.max(0, parent.doneHeight - Ui.px(5))
                                        width: parent.width
                                        height: parent.extraHeight + (parent.doneHeight > 0 ? Ui.px(5) : 0)
                                        radius: Ui.px(5)
                                        color: Qt.alpha(roles.accent, bar.modelData.current ? .45 : .28)
                                    }
                                    Rectangle {
                                        anchors.bottom: parent.bottom
                                        width: parent.width
                                        height: parent.doneHeight
                                        radius: Ui.px(5)
                                        color: bar.modelData.current ? roles.accent : Qt.alpha(roles.accent, .55)
                                    }
                                    AppText { visible: barHover.hovered; anchors.horizontalCenter: parent.horizontalCenter; anchors.bottom: parent.bottom; anchors.bottomMargin: parent.doneHeight + parent.extraHeight + Ui.px(4); text: bar.modelData.text; font.pixelSize: Ui.caption; font.weight: Font.DemiBold }
                                }
                                AppText { anchors.horizontalCenter: parent.horizontalCenter; text: bar.modelData.label; font.pixelSize: Ui.caption; muted: !bar.modelData.current; font.weight: bar.modelData.current ? Font.DemiBold : Font.Normal }
                            }
                        }
                    }
                    AppText { Layout.fillWidth: true; visible: text !== ""; text: weekly.kept.text ? qsTr("Last 30 days: %1").arg(weekly.kept.text) : ""; muted: true; small: true }
                }
                // Reviews: what waits, and how well they went.
                Card {
                    readonly property var r: backend.progress.reviews || ({})
                    id: reviewCard
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: Ui.px(12)
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Ui.px(6)
                        AppText { text: qsTr("Reviews"); font.weight: Font.DemiBold; font.pixelSize: Ui.base + 1 }
                        HelpTip { body: qsTr("Remembered: the share of reviews of the last 30 days you rated Good or Easy. Around 90% is the aim; much less means reviews come too late, and the Recall setting can bring them sooner.") }
                        Item { Layout.fillWidth: true }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Ui.px(24)
                        Repeater {
                            model: [[reviewCard.r.due || 0, qsTr("due now"), (reviewCard.r.due || 0) > 10 ? roles.warning : roles.text],
                                    [reviewCard.r.done || 0, qsTr("done in 30 days"), roles.text],
                                    [reviewCard.r.recall !== undefined && reviewCard.r.recall !== null ? reviewCard.r.recall + "%" : "–", qsTr("remembered"),
                                     (reviewCard.r.recall || 0) >= 85 ? roles.success : reviewCard.r.recall ? roles.warning : roles.textMuted]]
                            delegate: ColumnLayout {
                                required property var modelData
                                spacing: Ui.px(2)
                                AppText { text: parent.modelData[0]; font.family: Ui.displayFamily; font.pixelSize: Ui.title; font.weight: Font.Bold; color: parent.modelData[2] }
                                AppText { text: parent.modelData[1]; muted: true; font.pixelSize: Ui.caption }
                            }
                        }
                    }
                }
                Card {
                    id: estimate
                    readonly property var e: backend.progress.estimate || ({})
                    readonly property bool known: (e.points || "") !== ""
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: Ui.px(12)
                    SectionHead { title: qsTr("Estimated score") }
                    RowLayout {
                        visible: estimate.known
                        spacing: Ui.px(8)
                        AppText { text: estimate.e.points || ""; font.family: Ui.displayFamily; font.pixelSize: Ui.display; font.weight: Font.Bold; font.letterSpacing: -1 }
                        AppText { Layout.alignment: Qt.AlignBaseline; text: qsTr("of %1").arg(estimate.e.most || ""); muted: true }
                    }
                    Meter { visible: estimate.known; share: estimate.e.share || 0 }
                    RowLayout {
                        visible: estimate.known && (estimate.e.range || "") !== ""
                        spacing: Ui.px(4)
                        AppText { text: estimate.e.range || ""; small: true; font.weight: Font.DemiBold }
                        HelpTip { title: qsTr("Score range"); body: qsTr("The low end is what you would score if each subject went as badly as its recent answers still allow. Subjects you haven't practised count as guessed: a fifth of the points with five options, nothing where wrong answers cost points.") }
                    }
                    AppText { Layout.fillWidth: true; visible: text !== ""; text: estimate.known ? estimate.e.text || "" : qsTr("Practise each subject a little to see your estimated score"); muted: true; small: true; wrapMode: Text.Wrap }
                    AppText { Layout.fillWidth: true; visible: (covered.info.likely || 0) > 0; text: qsTr("Likely subjects stay out of it; bets count."); muted: true; small: true; wrapMode: Text.Wrap }
                }
                Card {
                    visible: (backend.progress.right || []).length > 0
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: Ui.px(14)
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Ui.px(8)
                        AppText { text: qsTr("Right answers by subject"); font.weight: Font.DemiBold; font.pixelSize: Ui.base + 1 }
                        HelpTip { body: qsTr("Share of right answers in the questions you logged, mock exams included. Click a subject to see its topics, the weakest first; a topic opens its page.") }
                        Item { Layout.fillWidth: true }
                    }
                    Repeater {
                        model: backend.progress.right || []
                        delegate: ColumnLayout {
                            id: rightRow
                            required property var modelData
                            readonly property int trend: modelData.trend || 0
                            property bool open: false
                            property var topics: []
                            Layout.fillWidth: true
                            spacing: Ui.px(6)
                            Item {
                                Layout.fillWidth: true
                                implicitHeight: subjectLine.implicitHeight + Ui.px(8)
                                RowGround {
                                    anchors.margins: -Ui.px(6)
                                    onClicked: {
                                        rightRow.open = !rightRow.open
                                        if (rightRow.open)
                                            rightRow.topics = backend.topicAnswers(rightRow.modelData.subject)
                                    }
                                }
                                ColumnLayout {
                                    id: subjectLine
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.verticalCenter: parent.verticalCenter
                                    spacing: Ui.px(6)
                                    RowLayout {
                                        Layout.fillWidth: true
                                        spacing: Ui.px(8)
                                        Icon {
                                            glyph: G.chevronRight
                                            size: Ui.base
                                            color: roles.textMuted
                                            rotation: rightRow.open ? 90 : 0
                                            Behavior on rotation { NumberAnimation { duration: Ui.fast; easing.type: Easing.OutCubic } }
                                        }
                                        AppText { Layout.fillWidth: true; Layout.minimumWidth: 0; Layout.maximumWidth: markrightRow.visible ? implicitWidth : -1; text: rightRow.modelData.name; elide: Text.ElideRight; small: true; font.weight: rightRow.open ? Font.DemiBold : Font.Normal }
                                        GuessMark { id: markrightRow; kind: backend.outsideOf(rightRow.modelData.name); compact: true }
                                        Item { visible: markrightRow.visible; Layout.fillWidth: true }
                                        AppText {
                                            visible: text !== ""
                                            text: rightRow.modelData.trendText || ""
                                            font.pixelSize: Ui.caption
                                            font.weight: Font.DemiBold
                                            color: rightRow.trend > 0 ? roles.success : rightRow.trend < 0 ? roles.danger : roles.textMuted
                                        }
                                        AppText { text: rightRow.modelData.text; muted: true; small: true }
                                    }
                                    Rectangle {
                                        visible: rightRow.modelData.enough
                                        Layout.fillWidth: true
                                        Layout.leftMargin: Ui.px(22)
                                        implicitHeight: Ui.px(6)
                                        radius: height / 2
                                        color: Qt.alpha(roles.text, .08)
                                        Rectangle {
                                            visible: rightRow.modelData.share > 0
                                            width: Math.max(parent.height, parent.width * Math.min(1, rightRow.modelData.share))
                                            height: parent.height
                                            radius: height / 2
                                            color: roles.kindQuestions
                                        }
                                    }
                                }
                            }
                            // Its topics, a thin line on the left tying them to the subject.
                            Item {
                                visible: rightRow.open
                                Layout.fillWidth: true
                                Layout.leftMargin: Ui.px(6)
                                implicitHeight: topicColumn.implicitHeight
                                Rectangle { width: 2; height: parent.height; radius: 1; color: Qt.alpha(roles.kindQuestions, .3) }
                                ColumnLayout {
                                    id: topicColumn
                                    anchors.left: parent.left
                                    anchors.leftMargin: Ui.px(14)
                                    anchors.right: parent.right
                                    spacing: 0
                                    AppText { visible: rightRow.topics.length === 0; text: qsTr("Only mock exams so far: no topic of its own."); muted: true; small: true }
                                    Repeater {
                                        model: rightRow.topics
                                        delegate: Item {
                                            id: topicLine
                                            required property var modelData
                                            Layout.fillWidth: true
                                            implicitHeight: Ui.px(38)
                                            RowGround { onClicked: page.app.openTopic(topicLine.modelData.topic) }
                                            AppText {
                                                id: topicName
                                                anchors.left: parent.left
                                                anchors.leftMargin: Ui.px(8)
                                                anchors.right: topicBar.left
                                                anchors.rightMargin: Ui.px(12)
                                                anchors.verticalCenter: parent.verticalCenter
                                                text: topicLine.modelData.name
                                                small: true
                                                elide: Text.ElideRight
                                            }
                                            Rectangle {
                                                id: topicBar
                                                anchors.right: topicCount.left
                                                anchors.rightMargin: Ui.px(10)
                                                anchors.verticalCenter: parent.verticalCenter
                                                width: Ui.px(70)
                                                height: Ui.px(5)
                                                radius: height / 2
                                                color: Qt.alpha(roles.text, .08)
                                                Rectangle {
                                                    width: Math.max(parent.height, parent.width * topicLine.modelData.share)
                                                    height: parent.height
                                                    radius: height / 2
                                                    color: !topicLine.modelData.enough ? roles.textMuted : topicLine.modelData.share >= .8 ? roles.success : topicLine.modelData.share >= .6 ? roles.kindQuestions : roles.warning
                                                }
                                            }
                                            AppText {
                                                id: topicCount
                                                anchors.right: parent.right
                                                anchors.rightMargin: Ui.px(8)
                                                anchors.verticalCenter: parent.verticalCenter
                                                width: Ui.px(96)
                                                horizontalAlignment: Text.AlignRight
                                                text: topicLine.modelData.percent + " · " + topicLine.modelData.text
                                                muted: true
                                                small: true
                                                font.features: { "tnum": 1 }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
                // Mastery by subject, like the right answers: a subject opens
                // its measured topics, the weakest first.
                Card {
                    visible: (backend.progress.weakSubjects || []).length > 0
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: Ui.px(14)
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Ui.px(8)
                        AppText { text: qsTr("Topics to strengthen"); font.weight: Font.DemiBold; font.pixelSize: Ui.base + 1 }
                        HelpTip { body: qsTr("Mastery of each topic, from its questions and reviews, shown once it has at least 5 questions. The bar of a subject is the mean of its measured topics; below 66% a topic needs strengthening. Click a subject to see its topics, the weakest first; a topic opens its page.") }
                        Item { Layout.fillWidth: true }
                    }
                    Repeater {
                        model: backend.progress.weakSubjects || []
                        delegate: ColumnLayout {
                            id: weakRow
                            required property var modelData
                            property bool open: false
                            Layout.fillWidth: true
                            spacing: Ui.px(6)
                            Item {
                                Layout.fillWidth: true
                                implicitHeight: weakLine.implicitHeight + Ui.px(8)
                                RowGround { anchors.margins: -Ui.px(6); onClicked: weakRow.open = !weakRow.open }
                                ColumnLayout {
                                    id: weakLine
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.verticalCenter: parent.verticalCenter
                                    spacing: Ui.px(6)
                                    RowLayout {
                                        Layout.fillWidth: true
                                        spacing: Ui.px(8)
                                        Icon {
                                            glyph: G.chevronRight
                                            size: Ui.base
                                            color: roles.textMuted
                                            rotation: weakRow.open ? 90 : 0
                                            Behavior on rotation { NumberAnimation { duration: Ui.fast; easing.type: Easing.OutCubic } }
                                        }
                                        AppText { Layout.fillWidth: true; Layout.minimumWidth: 0; Layout.maximumWidth: markweakRow.visible ? implicitWidth : -1; text: weakRow.modelData.name; elide: Text.ElideRight; small: true; font.weight: weakRow.open ? Font.DemiBold : Font.Normal }
                                        GuessMark { id: markweakRow; kind: backend.outsideOf(weakRow.modelData.name); compact: true }
                                        Item { visible: markweakRow.visible; Layout.fillWidth: true }
                                        AppText { text: weakRow.modelData.text; small: true; muted: weakRow.modelData.weak === 0; color: weakRow.modelData.weak > 0 ? roles.warning : roles.textMuted }
                                    }
                                    Rectangle {
                                        Layout.fillWidth: true
                                        Layout.leftMargin: Ui.px(22)
                                        implicitHeight: Ui.px(6)
                                        radius: height / 2
                                        color: Qt.alpha(roles.text, .08)
                                        Rectangle {
                                            width: Math.max(parent.height, parent.width * Math.min(1, weakRow.modelData.share))
                                            height: parent.height
                                            radius: height / 2
                                            color: roles.kindQuestions
                                        }
                                    }
                                }
                            }
                            Item {
                                visible: weakRow.open
                                Layout.fillWidth: true
                                Layout.leftMargin: Ui.px(6)
                                implicitHeight: weakTopics.implicitHeight
                                Rectangle { width: 2; height: parent.height; radius: 1; color: Qt.alpha(roles.kindQuestions, .3) }
                                ColumnLayout {
                                    id: weakTopics
                                    anchors.left: parent.left
                                    anchors.leftMargin: Ui.px(14)
                                    anchors.right: parent.right
                                    spacing: 0
                                    Repeater {
                                        model: weakRow.modelData.topics
                                        delegate: Item {
                                            id: weakTopic
                                            required property var modelData
                                            Layout.fillWidth: true
                                            implicitHeight: Ui.px(38)
                                            RowGround { onClicked: page.app.openTopic(weakTopic.modelData.topic) }
                                            AppText {
                                                anchors.left: parent.left
                                                anchors.leftMargin: Ui.px(8)
                                                anchors.right: weakBar.left
                                                anchors.rightMargin: Ui.px(12)
                                                anchors.verticalCenter: parent.verticalCenter
                                                text: weakTopic.modelData.name
                                                small: true
                                                elide: Text.ElideRight
                                            }
                                            Rectangle {
                                                id: weakBar
                                                anchors.right: weakPercent.left
                                                anchors.rightMargin: Ui.px(10)
                                                anchors.verticalCenter: parent.verticalCenter
                                                width: Ui.px(70)
                                                height: Ui.px(5)
                                                radius: height / 2
                                                color: Qt.alpha(roles.text, .08)
                                                Rectangle {
                                                    width: Math.max(parent.height, parent.width * weakTopic.modelData.share)
                                                    height: parent.height
                                                    radius: height / 2
                                                    color: weakTopic.modelData.weak ? roles.warning : weakTopic.modelData.share >= .85 ? roles.success : roles.kindQuestions
                                                }
                                            }
                                            AppText {
                                                id: weakPercent
                                                anchors.right: parent.right
                                                anchors.rightMargin: Ui.px(8)
                                                anchors.verticalCenter: parent.verticalCenter
                                                width: Ui.px(44)
                                                horizontalAlignment: Text.AlignRight
                                                text: weakTopic.modelData.percent
                                                muted: true
                                                small: true
                                                font.features: { "tnum": 1 }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
                // The mastered topics, the other way round: the strongest first.
                Card {
                    visible: (backend.progress.strongSubjects || []).length > 0
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: Ui.px(14)
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Ui.px(8)
                        AppText { text: qsTr("Strongest topics"); font.weight: Font.DemiBold; font.pixelSize: Ui.base + 1 }
                        HelpTip { body: qsTr("The topics you master, 66% or more from their questions and reviews, once they have at least 5 questions; the strongest first. A strong topic still needs its reviews on time to stay so. Click a subject to see its topics; a topic opens its page.") }
                        Item { Layout.fillWidth: true }
                    }
                    Repeater {
                        model: backend.progress.strongSubjects || []
                        delegate: ColumnLayout {
                            id: strongRow
                            required property var modelData
                            property bool open: false
                            Layout.fillWidth: true
                            spacing: Ui.px(6)
                            Item {
                                Layout.fillWidth: true
                                implicitHeight: strongLine.implicitHeight + Ui.px(8)
                                RowGround { anchors.margins: -Ui.px(6); onClicked: strongRow.open = !strongRow.open }
                                ColumnLayout {
                                    id: strongLine
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.verticalCenter: parent.verticalCenter
                                    spacing: Ui.px(6)
                                    RowLayout {
                                        Layout.fillWidth: true
                                        spacing: Ui.px(8)
                                        Icon {
                                            glyph: G.chevronRight
                                            size: Ui.base
                                            color: roles.textMuted
                                            rotation: strongRow.open ? 90 : 0
                                            Behavior on rotation { NumberAnimation { duration: Ui.fast; easing.type: Easing.OutCubic } }
                                        }
                                        AppText { Layout.fillWidth: true; Layout.minimumWidth: 0; Layout.maximumWidth: markstrongRow.visible ? implicitWidth : -1; text: strongRow.modelData.name; elide: Text.ElideRight; small: true; font.weight: strongRow.open ? Font.DemiBold : Font.Normal }
                                        GuessMark { id: markstrongRow; kind: backend.outsideOf(strongRow.modelData.name); compact: true }
                                        Item { visible: markstrongRow.visible; Layout.fillWidth: true }
                                        AppText { text: strongRow.modelData.text; small: true; color: roles.success }
                                    }
                                    Rectangle {
                                        Layout.fillWidth: true
                                        Layout.leftMargin: Ui.px(22)
                                        implicitHeight: Ui.px(6)
                                        radius: height / 2
                                        color: Qt.alpha(roles.text, .08)
                                        Rectangle {
                                            width: Math.max(parent.height, parent.width * Math.min(1, strongRow.modelData.share))
                                            height: parent.height
                                            radius: height / 2
                                            color: roles.success
                                        }
                                    }
                                }
                            }
                            Item {
                                visible: strongRow.open
                                Layout.fillWidth: true
                                Layout.leftMargin: Ui.px(6)
                                implicitHeight: strongTopics.implicitHeight
                                Rectangle { width: 2; height: parent.height; radius: 1; color: Qt.alpha(roles.kindQuestions, .3) }
                                ColumnLayout {
                                    id: strongTopics
                                    anchors.left: parent.left
                                    anchors.leftMargin: Ui.px(14)
                                    anchors.right: parent.right
                                    spacing: 0
                                    Repeater {
                                        model: strongRow.modelData.topics
                                        delegate: Item {
                                            id: strongTopic
                                            required property var modelData
                                            Layout.fillWidth: true
                                            implicitHeight: Ui.px(38)
                                            RowGround { onClicked: page.app.openTopic(strongTopic.modelData.topic) }
                                            AppText {
                                                anchors.left: parent.left
                                                anchors.leftMargin: Ui.px(8)
                                                anchors.right: strongBar.left
                                                anchors.rightMargin: Ui.px(12)
                                                anchors.verticalCenter: parent.verticalCenter
                                                text: strongTopic.modelData.name
                                                small: true
                                                elide: Text.ElideRight
                                            }
                                            Rectangle {
                                                id: strongBar
                                                anchors.right: strongPercent.left
                                                anchors.rightMargin: Ui.px(10)
                                                anchors.verticalCenter: parent.verticalCenter
                                                width: Ui.px(70)
                                                height: Ui.px(5)
                                                radius: height / 2
                                                color: Qt.alpha(roles.text, .08)
                                                Rectangle {
                                                    width: Math.max(parent.height, parent.width * strongTopic.modelData.share)
                                                    height: parent.height
                                                    radius: height / 2
                                                    color: strongTopic.modelData.weak ? roles.warning : strongTopic.modelData.share >= .85 ? roles.success : roles.kindQuestions
                                                }
                                            }
                                            AppText {
                                                id: strongPercent
                                                anchors.right: parent.right
                                                anchors.rightMargin: Ui.px(8)
                                                anchors.verticalCenter: parent.verticalCenter
                                                width: Ui.px(44)
                                                horizontalAlignment: Text.AlignRight
                                                text: strongTopic.modelData.percent
                                                muted: true
                                                small: true
                                                font.features: { "tnum": 1 }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
                // Right answers by the board that set the questions, from the
                // exams imported with one.
                Card {
                    visible: (backend.progress.boards || []).length > 0
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: Ui.px(14)
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Ui.px(8)
                        AppText { text: qsTr("Right answers by board"); font.weight: Font.DemiBold; font.pixelSize: Ui.base + 1 }
                        HelpTip { body: qsTr("From the exams you imported with a board, typed or read from the PDF (as in a TEC notebook), only the questions of your plan's subjects. With few questions, a board says little.") }
                        Item { Layout.fillWidth: true }
                    }
                    Repeater {
                        model: backend.progress.boards || []
                        delegate: Meter { required property var modelData; name: modelData.name; detail: modelData.text; share: modelData.share }
                    }
                }
                Card {
                    visible: (backend.progress.subjects || []).length > 0
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: Ui.px(14)
                    SectionHead { title: qsTr("Time by subject"); detail: qsTr("last 30 days") }
                    Repeater {
                        model: backend.progress.subjects || []
                        delegate: Meter { required property var modelData; name: modelData.name; detail: modelData.time; share: modelData.share }
                    }
                }
                // Which subjects come back most in review, and which topics of
                // each: a bar for the subject, its top topics in one quiet line.
                Card {
                    visible: (backend.progress.reviewed || []).length > 0
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: Ui.px(14)
                    SectionHead { title: qsTr("Most reviewed"); detail: backend.progress.reviewTotal || "" }
                    Repeater {
                        model: backend.progress.reviewed || []
                        delegate: ColumnLayout {
                            id: reviewedRow
                            required property var modelData
                            Layout.fillWidth: true
                            spacing: Ui.px(5)
                            Meter { Layout.fillWidth: true; name: reviewedRow.modelData.name; detail: reviewedRow.modelData.count; share: reviewedRow.modelData.share; ink: roles.kindReview }
                            AppText { Layout.fillWidth: true; text: reviewedRow.modelData.topics; muted: true; small: true; elide: Text.ElideRight }
                        }
                    }
                }
                Card {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: Ui.px(12)
                    SectionHead { title: qsTr("Mock exams") }
                    AppText { Layout.fillWidth: true; visible: text !== ""; text: backend.progress.mockText || ""; muted: true; wrapMode: Text.Wrap }
                    AppText { Layout.fillWidth: true; visible: (covered.info.likely || 0) > 0; text: qsTr("They include the likely subjects, by their weight: compare them with the estimated score with that in mind."); muted: true; small: true; wrapMode: Text.Wrap }
                    Repeater {
                        model: backend.progress.mocks || []
                        delegate: ColumnLayout {
                            id: exam
                            required property var modelData
                            Layout.fillWidth: true
                            spacing: Ui.px(4)
                            Meter { name: exam.modelData.date + ", " + exam.modelData.size; detail: exam.modelData.text; share: exam.modelData.share; ink: roles.kindMock }
                            Row {
                                spacing: Ui.px(16)
                                AppButton { bare: true; text: qsTr("Attach mistakes"); onClicked: page.app.attach(0, exam.modelData.mock) }
                                AppButton { bare: true; danger: true; text: qsTr("Delete"); onClicked: backend.removeMock(exam.modelData.mock) }
                            }
                        }
                    }
                }
            }
            Item { implicitHeight: Ui.px(10) }
        }
    }
}
