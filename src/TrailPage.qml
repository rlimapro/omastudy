import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Item {
    id: page
    property var app
    property bool inDays: false
    property string turnKey
    readonly property var row: !inDays && queue.count && queue.currentIndex >= 0 ? backend.queueRows.at(queue.currentIndex) : null
    readonly property var day: inDays && days.count && days.currentIndex >= 0 ? backend.dayRows.at(days.currentIndex) : null

    function move(by) {
        if (inDays) {
            days.currentIndex = Math.max(0, Math.min(days.count - 1, days.currentIndex + by))
            return
        }
        let at = queue.currentIndex + by
        while (at >= 0 && at < queue.count && backend.queueRows.at(at).row === "head")
            at += by
        if (at >= 0 && at < queue.count)
            place(at)
        else if (by < 0)
            queue.positionViewAtBeginning()
    }
    function place(index) {
        inDays = false
        queue.currentIndex = index
        turnKey = backend.queueRows.at(index).key || ""
    }
    function home() {
        days.currentIndex = 0
        queue.currentIndex = -1
        inDays = false
        move(1)
        queue.positionViewAtBeginning()
        days.positionViewAtBeginning()
    }
    Connections {
        target: backend
        function onChanged() {
            const at = backend.queueRows.indexOf(page.turnKey)
            queue.currentIndex = at
            if (at < 0) {
                const side = page.inDays
                page.move(1)
                page.inDays = side
            }
        }
    }
    Component.onCompleted: home()

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Ui.margin
        anchors.bottomMargin: 0
        spacing: 0

        RowLayout {
            Layout.fillWidth: true
            spacing: Ui.px(18)
            AppText { text: backend.cycle.title || ""; font.pixelSize: Ui.title; font.bold: true; Layout.fillWidth: true }
            Repeater {
                model: Ui.narrow ? [] : [{ kind: "theory", name: qsTr("Theory") }, { kind: "questions", name: qsTr("Questions") }, { kind: "review", name: qsTr("Review") }]
                delegate: KindMark { required property var modelData; kind: modelData.kind; name: modelData.name; named: true }
            }
        }
        AppText {
            Layout.fillWidth: true
            Layout.topMargin: Ui.px(3)
            text: ruler.hoveredText || [backend.cycle.text, backend.cycle.because].filter(t => t).join(" ")
            muted: true
            wrapMode: Text.Wrap
        }
        CycleRuler {
            id: ruler
            Layout.fillWidth: true
            Layout.topMargin: Ui.px(12)
            implicitHeight: Ui.px(14)
            segments: backend.cycle.segments || []
            selected: page.row ? page.row.turn : 0
        }

        // With an exam date, what fits.
        ColumnLayout {
            visible: backend.plan.hasExam || false
            Layout.fillWidth: true
            Layout.topMargin: Ui.px(18)
            spacing: Ui.px(4)
            GridLayout {
                Layout.fillWidth: true
                columns: Ui.narrow ? 1 : 2
                AppText { text: backend.plan.examTitle || ""; font.bold: true; Layout.fillWidth: true }
                AppText { text: backend.plan.examFinal || ""; visible: text !== ""; muted: true; small: true }
            }
            Flow {
                Layout.fillWidth: true
                spacing: Ui.px(14)
                AppText { text: backend.plan.examFit || "" }
                AppText { text: backend.plan.complete || ""; muted: true }
                AppText { visible: text !== ""; text: backend.plan.essential || ""; muted: true }
                AppText { visible: text !== ""; text: backend.plan.out || ""; muted: true }
            }
            AppText { text: backend.plan.coverage || ""; muted: true; Layout.fillWidth: true; wrapMode: Text.Wrap }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.topMargin: Ui.px(20)
            spacing: Ui.px(30)

            ColumnLayout {
                visible: Ui.wide || !page.inDays
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: Ui.px(4)
                RowLayout {
                    Layout.fillWidth: true
                    AppText { text: qsTr("Queue"); font.bold: true; Layout.fillWidth: true }
                    AppText { text: backend.cycle.finished || ""; muted: true; small: true }
                }
                ListView {
                    id: queue
                    objectName: "queueList"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: backend.queueRows
                    boundsBehavior: Flickable.StopAtBounds
                    highlightMoveDuration: 0
                    ScrollBar.vertical: ScrollMark {}
                    delegate: Item {
                        id: item
                        required property var row
                        required property int index
                        readonly property bool head: row.row === "head"
                        readonly property bool mine: !head && row.task > 0 && row.task === backend.timer.taskId
                        width: ListView.view.width - Ui.px(8)  // room for the scroll bar
                        height: Ui.px(head ? 28 : Ui.narrow ? 48 : 33)
                        AppText {
                            visible: item.head
                            anchors.left: parent.left
                            anchors.leftMargin: Ui.px(9)
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: Ui.px(5)
                            text: item.row.title || ""
                            muted: true
                            small: true
                        }
                        Item {
                            visible: !item.head
                            anchors.fill: parent
                            Accessible.role: Accessible.ListItem
                            Accessible.name: item.head ? "" : [item.row.number, item.row.subject, item.row.topic, item.row.day].join(", ")
                            RowGround {
                                current: item.mine
                                cursor: item.ListView.isCurrentItem && !page.inDays
                                onClicked: page.place(item.index)
                                onDoubleClicked: page.app.enter()
                            }
                            AppText { id: number; anchors.left: parent.left; anchors.leftMargin: Ui.px(9); width: Ui.px(24); anchors.verticalCenter: subject.verticalCenter; text: item.row.number || ""; muted: true; small: true }
                            AppText {
                                id: subject
                                anchors.left: parent.left
                                anchors.leftMargin: Ui.px(40)
                                y: Ui.narrow ? Ui.px(7) : (parent.height - height) / 2
                                width: Ui.narrow ? parent.width - squares.width - day.width - Ui.px(71) : Math.min(Ui.px(190), parent.width * .32)
                                text: item.row.subject || ""
                            }
                            KindMark { id: kind; anchors.left: Ui.narrow ? subject.left : subject.right; anchors.leftMargin: Ui.narrow ? 0 : Ui.px(14); anchors.verticalCenter: topic.verticalCenter; kind: item.row.kind || "" }
                            AppText {
                                id: topic
                                anchors.left: kind.left
                                anchors.leftMargin: Ui.px(17)
                                y: Ui.narrow ? Ui.px(27) : (parent.height - height) / 2
                                width: parent.width - Ui.px(67) - (Ui.narrow ? 0 : subject.width + squares.width + day.width + Ui.px(35))
                                text: [item.row.topic, item.row.essential ? qsTr("essential") : ""].filter(t => t).join(", ")
                                muted: true
                                small: true
                            }
                            FocusSquares {
                                id: squares
                                anchors.right: day.left
                                anchors.rightMargin: Ui.px(12)
                                anchors.verticalCenter: subject.verticalCenter
                                total: item.row.focuses || 0
                                done: item.mine ? backend.timer.focusSecs / 60 / Math.max(1, backend.settings.focus) : item.row.done || 0
                            }
                            AppText {
                                id: day
                                anchors.right: parent.right
                                anchors.rightMargin: Ui.px(9)
                                width: Math.max(Ui.px(52), implicitWidth)
                                horizontalAlignment: Text.AlignRight
                                anchors.verticalCenter: subject.verticalCenter
                                text: item.row.pinned && !item.row.today ? qsTr("pinned %1").arg(item.row.day) : item.row.day || ""
                                color: item.row.pinned ? roles.text : roles.textMuted
                                small: true
                            }
                        }
                    }
                }
            }

            ColumnLayout {
                visible: Ui.wide || page.inDays
                Layout.fillWidth: !Ui.wide
                Layout.preferredWidth: Ui.side
                Layout.maximumWidth: Ui.wide ? Ui.side : Infinity
                Layout.fillHeight: true
                spacing: Ui.px(4)
                RowLayout {
                    Layout.fillWidth: true
                    AppText { text: qsTr("Coming days"); font.bold: true; Layout.fillWidth: true }
                    AppText { text: qsTr("forecast"); muted: true; small: true }
                }
                ListView {
                    id: days
                    objectName: "dayList"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: backend.dayRows
                    boundsBehavior: Flickable.StopAtBounds
                    highlightMoveDuration: 0
                    ScrollBar.vertical: ScrollMark {}
                    delegate: Item {
                        id: cell
                        required property var row
                        required property int index
                        width: ListView.view.width - Ui.px(8)  // room for the scroll bar
                        height: lines.implicitHeight + Ui.px(15)
                        Accessible.role: Accessible.ListItem
                        Accessible.name: [row.title, row.count, row.reviews, row.subjects, row.note].filter(t => t).join(", ")
                        RowGround {
                            cursor: cell.ListView.isCurrentItem && page.inDays
                            onClicked: { page.inDays = true; days.currentIndex = cell.index }
                            onDoubleClicked: page.app.openHours(cell.row.date)
                        }
                        Column {
                            id: lines
                            anchors.verticalCenter: parent.verticalCenter
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.margins: Ui.px(6)
                            spacing: Ui.px(3)
                            Item {
                                width: parent.width
                                height: name.implicitHeight
                                AppText { id: name; anchors.left: parent.left; text: cell.row.title }
                                AppText { anchors.right: parent.right; anchors.baseline: name.baseline; text: cell.row.count; muted: true; small: true }
                            }
                            KindMark { visible: cell.row.reviews !== ""; kind: "review"; named: true; name: cell.row.reviews }
                            AppText { visible: text !== ""; width: parent.width; text: [cell.row.subjects, cell.row.note].filter(t => t).join(". "); muted: true; small: true; wrapMode: Text.Wrap }
                        }
                    }
                }
            }
        }
    }
}
