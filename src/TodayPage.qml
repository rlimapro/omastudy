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

    GridLayout {
        anchors.fill: parent
        anchors.margins: Ui.margin
        anchors.bottomMargin: 0
        columns: Ui.wide ? 2 : 1
        columnSpacing: Ui.px(30)
        rowSpacing: Ui.px(16)

        SessionCard {
            visible: !Ui.wide
            app: page.app
            Layout.fillWidth: true
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            AppText {
                Layout.fillWidth: true
                text: backend.today.title || ""
                font.pixelSize: Ui.title
                font.bold: true
            }
            AppText {
                Layout.fillWidth: true
                Layout.topMargin: Ui.px(3)
                Layout.bottomMargin: Ui.px(14)
                objectName: "summary"
                text: backend.today.summary || ""
                visible: list.count > 0
                muted: true
                wrapMode: Text.Wrap
            }

            ListView {
                id: list
                objectName: "todayList"
                Layout.fillWidth: true
                Layout.fillHeight: backend.today.kind === "tasks"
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
                    height: Math.max(Ui.px(row.inBlock ? 34 : 56), words.implicitHeight + Ui.px(18))
                    Accessible.role: Accessible.ListItem
                    Accessible.name: [row.kindName, row.title, row.detail, row.done ? qsTr("done") : ""].join(", ")

                    RowGround {
                        current: item.mine
                        cursor: item.ListView.isCurrentItem && page.app.showCursor
                        onClicked: page.place(item.index)
                        onDoubleClicked: page.app.enter()
                    }
                    AppText {
                        visible: item.row.done || item.mine
                        anchors.left: parent.left
                        anchors.leftMargin: Ui.px(12)
                        anchors.verticalCenter: parent.verticalCenter
                        text: item.row.done ? "✓" : ""
                        color: roles.success
                    }
                    // Playing or paused, beside the row under way.
                    Row {
                        visible: item.mine
                        anchors.left: parent.left
                        anchors.leftMargin: Ui.px(13)
                        anchors.verticalCenter: parent.verticalCenter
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
                        visible: !item.row.inBlock
                        anchors.left: parent.left
                        anchors.leftMargin: Ui.px(38)
                        anchors.verticalCenter: Ui.narrow ? undefined : parent.verticalCenter
                        anchors.top: Ui.narrow ? words.top : undefined
                        kind: item.row.kind
                        name: item.row.kindName
                        named: !Ui.narrow
                        muted: item.row.done
                    }
                    Column {
                        id: words
                        anchors.left: parent.left
                        anchors.leftMargin: Ui.px(Ui.narrow ? 58 : 132)
                        anchors.right: boxes.left
                        anchors.rightMargin: Ui.px(14)
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: Ui.px(3)
                        AppText {
                            width: parent.width
                            text: item.row.title
                            muted: item.row.done
                            font.strikeout: item.row.done
                        }
                        AppText {
                            width: parent.width
                            visible: !item.row.inBlock || !Ui.narrow
                            text: item.row.detail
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

            // Nothing left: say why, and what may come next.
            Column {
                visible: backend.today.kind !== "tasks"
                Layout.fillWidth: true
                Layout.topMargin: Ui.px(list.count ? 22 : 10)
                spacing: Ui.px(8)
                AppText { objectName: "emptyText"; width: parent.width; text: backend.today.message || ""; font.pixelSize: Math.round(Ui.base * 1.2); wrapMode: Text.Wrap }
                AppText { width: parent.width; visible: text !== ""; text: backend.today.kind === "done" ? backend.cycle.next || "" : ""; muted: true; wrapMode: Text.Wrap }
                AppButton {
                    visible: (backend.today.action || "") !== ""
                    primary: true
                    key: "Space"
                    text: backend.today.action || ""
                    onClicked: page.app.space()
                }
            }
            Item { Layout.fillHeight: backend.today.kind !== "tasks"; Layout.fillWidth: true }

            // Without the right column, the cycle in one line.
            ColumnLayout {
                visible: !Ui.wide && !Ui.low && backend.cycle.number > 0
                Layout.fillWidth: true
                Layout.topMargin: Ui.px(10)
                Layout.bottomMargin: Ui.px(10)
                spacing: Ui.px(6)
                RowLayout {
                    Layout.fillWidth: true
                    AppText { text: backend.cycle.title || ""; font.bold: true; Layout.fillWidth: true }
                    AppText { text: backend.cycle.count || ""; muted: true; small: true }
                }
                CycleRuler {
                    Layout.fillWidth: true
                    segments: backend.cycle.segments || []
                    onClicked: page.app.go("trail")
                }
            }
        }

        Flickable {
            visible: Ui.wide
            Layout.preferredWidth: Ui.side
            Layout.fillHeight: true
            contentHeight: side.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            interactive: contentHeight > height
            clip: true

            Column {
                id: side
                width: parent.width
                spacing: Ui.px(17)

                SessionCard { width: parent.width; app: page.app }

                Column {
                    visible: !Ui.low && backend.cycle.number > 0
                    width: parent.width
                    spacing: Ui.px(8)
                    Item {
                        width: parent.width
                        height: cycleTitle.implicitHeight
                        AppText { id: cycleTitle; anchors.left: parent.left; text: backend.cycle.title || ""; font.bold: true }
                        AppText { anchors.right: parent.right; anchors.baseline: cycleTitle.baseline; text: backend.cycle.count || ""; muted: true; small: true }
                    }
                    CycleRuler {
                        width: parent.width
                        segments: backend.cycle.segments || []
                        onClicked: page.app.go("trail")
                    }
                    AppText { width: parent.width; text: backend.cycle.next || ""; visible: text !== ""; muted: true; small: true; wrapMode: Text.Wrap }
                }
                Rectangle { visible: !Ui.low; width: parent.width; height: 1; color: roles.border }

                Column {
                    visible: !Ui.low
                    width: parent.width
                    spacing: Ui.px(9)
                    Item {
                        width: parent.width
                        height: weekTitle.implicitHeight
                        AppText { id: weekTitle; anchors.left: parent.left; text: qsTr("This week"); font.bold: true }
                        AppText { anchors.right: parent.right; anchors.baseline: weekTitle.baseline; text: backend.week.text || ""; muted: true; small: true }
                    }
                    Row {
                        id: bars
                        width: parent.width
                        spacing: Ui.px(7)
                        readonly property int most: Math.max(1, ...(backend.week.days || []).map(d => Math.max(d.planned, d.done)))
                        Repeater {
                            model: backend.week.days || []
                            delegate: Column {
                                id: day
                                required property var modelData
                                width: (bars.width - 6 * bars.spacing) / 7
                                spacing: Ui.px(4)
                                Item {
                                    width: parent.width
                                    height: Ui.px(50)
                                    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: parent.height * day.modelData.planned / bars.most; color: roles.track }
                                    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: parent.height * day.modelData.done / bars.most; color: roles.accent }
                                }
                                AppText {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    text: day.modelData.label
                                    small: true
                                    muted: !day.modelData.today
                                }
                            }
                        }
                    }
                }
                Rectangle { visible: !Ui.low; width: parent.width; height: 1; color: roles.border }

                Column {
                    visible: !Ui.low
                    spacing: Ui.px(2)
                    AppText { text: backend.progress.streak || ""; font.pixelSize: Math.round(Ui.base * 1.4) }
                    AppText { text: qsTr("in a row"); muted: true; small: true }
                }
                Item { width: 1; height: Ui.px(8) }
            }
        }
    }
}
