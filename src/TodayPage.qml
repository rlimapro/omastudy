import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Item {
    id: page
    property var app
    readonly property var row: list.currentIndex >= 0 && list.count && backend.todayRows.revision >= 0 ? backend.todayRows.at(list.currentIndex) : null
    property string cursorKey

    // The next thing to start, from the cursor down, or else from the top.
    function nextTask() {
        const all = []
        for (let i = 0; i < list.count; ++i)
            all.push(backend.todayRows.at(i))
        const open = r => r.row === "task" && !r.done
        return all.slice(Math.max(0, list.currentIndex)).find(open) || all.find(open) || null
    }
    function toNext() {
        for (let i = 0; i < list.count; ++i) {
            const r = backend.todayRows.at(i)
            if (r.row === "task" && !r.done)
                return place(i)
        }
        place(0)
    }
    function place(index) {
        list.currentIndex = Math.max(0, Math.min(list.count - 1, index))
        cursorKey = list.count ? backend.todayRows.at(list.currentIndex).key : ""
        app.nextRow = nextTask()
    }
    function move(by) { place(list.currentIndex + by) }

    Connections {
        target: backend
        function onChanged() {
            const at = backend.todayRows.indexOf(page.cursorKey)
            if (at >= 0)
                page.place(at)
            else
                page.toNext()
        }
    }
    Component.onCompleted: toNext()

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Ui.margin
        anchors.bottomMargin: 0
        spacing: Ui.px(20)

        PageHead { visible: !Ui.low; eyebrow: qsTr("Today"); title: backend.today.title || ""; subtitle: list.count > 0 ? backend.today.summary || "" : "" }
        SessionCard { app: page.app; Layout.fillWidth: true }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.bottomMargin: Ui.px(18)
            spacing: Ui.px(20)

        // Today's tasks, in a card of their own.
        // With focuses left it takes the room there is; once the day is done
        // it fits what it holds, so the padding below stays the same.
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: Ui.px(120)
            Layout.alignment: Qt.AlignTop
            Layout.preferredHeight: tasksColumn.implicitHeight + Ui.px(16) + Ui.px(8) + Ui.px(10)
            Layout.maximumHeight: backend.today.kind === "tasks" ? Number.POSITIVE_INFINITY : Layout.preferredHeight
            radius: Ui.radius
            color: Ui.raised
            border.width: 1
            border.color: Ui.line

        ColumnLayout {
            id: tasksColumn
            anchors.fill: parent
            anchors.margins: Ui.px(8)
            anchors.topMargin: Ui.px(16)
            spacing: 0

            SectionHead {
                visible: list.count > 0
                Layout.leftMargin: Ui.inset
                Layout.rightMargin: Ui.inset
                Layout.bottomMargin: Ui.px(8)
                title: qsTr("Today's tasks")
                detail: backend.today.kind === "done" ? qsTr("All done") : ""
            }

            ListView {
                id: list
                objectName: "todayList"
                Layout.fillWidth: true
                // Always free to shrink and scroll, so the line under it
                // (the day done, study more) stays inside the card.
                Layout.fillHeight: true
                Layout.maximumHeight: backend.today.kind === "tasks" ? Number.POSITIVE_INFINITY : contentHeight
                Layout.preferredHeight: contentHeight
                Layout.minimumHeight: 0
                clip: true
                model: backend.todayRows
                boundsBehavior: Flickable.StopAtBounds
                highlightMoveDuration: 0
                ScrollBar.vertical: ScrollMark {}

                delegate: Item {
                    id: item
                    required property var row
                    required property int index
                    readonly property bool mine: backend.timer.active && row.task === backend.timer.taskId && row.row === "task"
                    readonly property real progress: mine ? backend.timer.focusSecs / 60 / Math.max(1, backend.settings.focus)
                                                     : row.done ? row.focuses : row.doneFocuses || 0
                    width: ListView.view.width - (list.contentHeight > list.height + 1 ? Ui.px(8) : 0)
                    // What is done steps back into one line.
                    readonly property bool brief: row.done || row.inBlock
                    height: words.implicitHeight + Ui.px(brief ? 14 : 22)
                    Accessible.role: Accessible.ListItem
                    Accessible.name: [row.kindName, row.title, row.detail, row.done ? qsTr("done") : ""].join(", ")

                    RowGround {
                        current: item.mine
                        cursor: item.ListView.isCurrentItem && page.app.showCursor
                        onClicked: page.place(item.index)
                        onDoubleClicked: page.app.enter()
                    }
                    Rectangle {
                        visible: item.row.done
                        anchors.left: parent.left
                        anchors.leftMargin: Ui.inset - Ui.px(3)
                        anchors.verticalCenter: words.verticalCenter
                        width: Ui.px(16)
                        height: width
                        radius: width / 2
                        color: Qt.alpha(roles.success, .16)
                        Icon { anchors.centerIn: parent; glyph: G.check; size: Ui.px(11); color: roles.success }
                    }
                    // Playing or paused, beside the row under way.
                    Row {
                        visible: item.mine
                        anchors.left: parent.left
                        anchors.leftMargin: Ui.inset
                        anchors.top: words.top
                        anchors.topMargin: Ui.px(5)
                        spacing: Ui.px(2)
                        Rectangle { visible: backend.timer.paused; width: Ui.px(3); height: Ui.px(9); color: roles.accent }
                        Rectangle { visible: backend.timer.paused; width: Ui.px(3); height: Ui.px(9); color: roles.accent }
                        Canvas {
                            visible: !backend.timer.paused
                            width: Ui.px(8)
                            height: Ui.px(10)
                            property color ink: roles.accent
                            onInkChanged: requestPaint()
                            onPaint: {
                                const c = getContext("2d")
                                c.reset()
                                c.fillStyle = ink
                                c.moveTo(0, 0); c.lineTo(width, height / 2); c.lineTo(0, height); c.closePath(); c.fill()
                            }
                        }
                    }
                    KindMark {
                        id: kind
                        visible: !item.row.inBlock && !item.row.done && !item.mine
                        anchors.left: parent.left
                        anchors.leftMargin: Ui.inset
                        anchors.top: words.top
                        anchors.topMargin: Ui.px(4)
                        kind: item.row.kind
                    }
                    Column {
                        id: words
                        anchors.left: parent.left
                        anchors.leftMargin: Ui.inset + Ui.px(item.row.inBlock ? 38 : 24)
                        anchors.right: boxes.left
                        anchors.rightMargin: Ui.px(14)
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: Ui.px(3)
                        AppText {
                            width: parent.width
                            text: item.row.title
                            muted: item.row.done
                            font.weight: item.brief ? Font.Normal : Font.Medium
                        }
                        AppText {
                            width: parent.width
                            visible: !item.brief
                            text: item.row.kindName + ", " + item.row.detail
                            muted: true
                            small: true
                        }
                    }
                    FocusSquares {
                        id: boxes
                        anchors.right: parent.right
                        anchors.rightMargin: Ui.px(12)
                        anchors.verticalCenter: parent.verticalCenter
                        total: item.row.inBlock ? 0 : item.row.focuses
                        done: item.progress
                    }
                }
            }

            // Nothing left: say why, and what may come next. What comes after
            // today waits behind the "?", so the card stays one calm line.
            RowLayout {
                visible: backend.today.kind !== "tasks"
                Layout.fillWidth: true
                Layout.topMargin: Ui.px(list.count ? 18 : 10)
                Layout.bottomMargin: Ui.px(6)
                Layout.leftMargin: Ui.inset
                Layout.rightMargin: Ui.inset
                spacing: Ui.px(10)
                readonly property bool extraOk: ["done", "light", "off"].indexOf(backend.today.kind || "") >= 0
                AppText { objectName: "emptyText"; Layout.maximumWidth: Math.max(0, parent.width - Ui.px(parent.extraOk ? 40 : 220)); Layout.alignment: Qt.AlignVCenter; text: backend.today.message || ""; font.family: Ui.displayFamily; font.weight: Font.DemiBold; font.pixelSize: Ui.heading; wrapMode: Text.Wrap }
                HelpTip {
                    visible: backend.today.kind === "done" && (backend.cycle.upcoming || "") !== ""
                    title: qsTr("After today")
                    body: backend.cycle.upcoming || ""
                }
                Item { Layout.fillWidth: true }
                AppButton {
                    visible: !parent.extraOk && (backend.today.action || "") !== ""
                    primary: true
                    key: "Space"
                    glyph: G.play
                    text: backend.today.action || ""
                    onClicked: page.app.space()
                }
            }
            // After the day: more study, or questions already done to log.
            RowLayout {
                visible: ["done", "light", "off"].indexOf(backend.today.kind || "") >= 0
                Layout.fillWidth: true
                Layout.topMargin: Ui.px(4)
                Layout.bottomMargin: Ui.px(6)
                Layout.leftMargin: Ui.inset
                Layout.rightMargin: Ui.inset
                spacing: Ui.px(10)
                AppButton {
                    visible: (backend.today.action || "") !== ""
                    primary: true
                    key: "Space"
                    glyph: G.play
                    text: backend.today.action || ""
                    onClicked: page.app.space()
                }
                AppButton {
                    objectName: "extraButton"
                    glyph: G.target
                    text: qsTr("Log questions")
                    key: "E"
                    onClicked: page.app.openExtra()
                }
                HelpTip {
                    title: qsTr("Log questions")
                    body: qsTr("For questions done after the focuses, at night for instance. Pick the topic, say how many you got right and wrong, and the new mistakes go to its notebook. The time is optional: it counts in your hours and the streak, never against the plan or the cycle.")
                }
                Item { Layout.fillWidth: true }
            }
            Item { Layout.fillHeight: backend.today.kind !== "tasks"; Layout.fillWidth: true; Layout.minimumHeight: 0; Layout.preferredHeight: 0 }

            // Without the right column, the cycle in one line.
            ColumnLayout {
                visible: !Ui.wide && !Ui.low && backend.cycle.number > 0
                Layout.fillWidth: true
                Layout.topMargin: Ui.px(10)
                Layout.bottomMargin: Ui.px(10)
                Layout.leftMargin: Ui.inset
                Layout.rightMargin: Ui.inset
                spacing: Ui.px(8)
                SectionHead { title: backend.cycle.title || ""; detail: backend.cycle.count || "" }
                CycleRuler {
                    Layout.fillWidth: true
                    segments: backend.cycle.segments || []
                    onClicked: page.app.go("trail")
                }
            }
        }

        }

        Flickable {
            visible: Ui.wide
            Layout.preferredWidth: Ui.px(272)
            Layout.fillHeight: true
            contentHeight: side.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            interactive: contentHeight > height
            clip: true

            Column {
                id: side
                width: parent.width
                spacing: Ui.px(16)

                TodayStreak { width: parent.width; onClicked: page.app.go("progress") }
                Card {
                    visible: backend.cycle.number > 0
                    width: parent.width
                    padding: Ui.px(18)
                    spacing: Ui.px(10)
                    hoverable: true
                    onClicked: page.app.go("trail")
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Ui.px(6)
                        AppText { text: backend.cycle.title || ""; font.weight: Font.DemiBold; font.pixelSize: Ui.base + 1 }
                        HelpTip {
                            title: qsTr("The study cycle")
                            body: qsTr("A round goes once through every subject, giving more focuses to the heavier and harder ones. Each arc of the ring is one subject's turn, as long as its focuses; it fills as you study. When the ring closes, the next round begins.")
                        }
                        Item { Layout.fillWidth: true }
                    }
                    CycleRing { segments: backend.cycle.segments || []; Layout.alignment: Qt.AlignHCenter }
                }
                Card {
                    width: parent.width
                    padding: Ui.px(18)
                    spacing: Ui.px(12)
                    SectionHead { title: qsTr("This week"); detail: backend.week.text || "" }
                    Row {
                        id: bars
                        Layout.fillWidth: true
                        spacing: Ui.px(7)
                        readonly property int most: Math.max(1, ...(backend.week.days || []).map(d => Math.max(d.planned, d.done)))
                        Repeater {
                            model: backend.week.days || []
                            delegate: Column {
                                id: day
                                required property var modelData
                                width: (bars.width - 6 * bars.spacing) / 7
                                spacing: Ui.px(5)
                                Item {
                                    width: parent.width
                                    height: Ui.px(40)
                                    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: Math.max(radius * 2, parent.height * day.modelData.planned / bars.most); radius: Ui.px(4); color: Qt.alpha(roles.text, .08) }
                                    Rectangle {
                                        visible: day.modelData.done > 0
                                        anchors.bottom: parent.bottom
                                        width: parent.width
                                        height: Math.max(radius * 2, parent.height * day.modelData.done / bars.most)
                                        radius: Ui.px(4)
                                        color: day.modelData.today ? roles.accent : Qt.alpha(roles.accent, .7)
                                        Behavior on height { NumberAnimation { duration: Ui.calm; easing.type: Easing.OutCubic } }
                                    }
                                }
                                AppText {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    text: day.modelData.label
                                    font.pixelSize: Ui.caption
                                    font.weight: day.modelData.today ? Font.Bold : Font.Normal
                                    muted: !day.modelData.today
                                }
                            }
                        }
                    }
                }
            }
        }
        }
    }
}
