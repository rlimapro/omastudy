import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// What comes after today, a line per day. A day opens to show its turns; the
// rest of the week only comes when asked for.
Item {
    id: page
    property var app
    property string key
    readonly property var row: list.count && list.currentIndex >= 0 && list.currentIndex < backend.trailRows.count && backend.trailRows.revision >= 0 ? backend.trailRows.at(list.currentIndex) : null
    readonly property var turn: row && row.row === "turn" && row.turn > 0 ? row : null

    function move(by) { place(list.currentIndex + by) }
    function place(index) {
        if (!list.count)
            return
        list.currentIndex = Math.max(0, Math.min(list.count - 1, index))
        key = backend.trailRows.at(list.currentIndex).key
    }
    function open(yes) {
        if (!row)
            return
        if (row.row === "day" && row.open !== yes)
            backend.openTrailDay(yes ? row.date : "")
        else if (row.row === "turn" && !yes)
            close()
    }
    function close() {
        key = "day" + row.date
        backend.openTrailDay("")
    }
    function enter() {
        if (row && row.row === "day")
            open(!row.open)
        else if (turn)
            app.openTurn(turn.turn)
    }
    Connections {
        target: backend
        function onChanged() {
            const at = backend.trailRows.indexOf(page.key)
            page.place(at >= 0 ? at : Math.max(0, list.currentIndex))
        }
    }
    Component.onCompleted: place(0)

    ColumnLayout {
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.topMargin: Ui.margin
        width: Math.min(parent.width - 2 * Ui.margin, Ui.px(760))
        spacing: 0

        AppText { Layout.fillWidth: true; text: qsTr("Coming days"); font.pixelSize: Ui.title; font.bold: true }
        AppText {
            Layout.fillWidth: true
            Layout.topMargin: Ui.px(3)
            text: backend.plan.hasExam ? [backend.plan.examTitle, backend.plan.examFit].filter(t => t).join(". ") : qsTr("What comes after today. It adjusts itself to what you study.")
            muted: true
            wrapMode: Text.Wrap
        }

        ListView {
            id: list
            objectName: "trailList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.topMargin: Ui.px(22)
            clip: true
            model: backend.trailRows
            boundsBehavior: Flickable.StopAtBounds
            highlightMoveDuration: 0
            ScrollBar.vertical: ScrollMark {}
            delegate: Item {
                id: item
                required property var row
                required property int index
                readonly property bool day: row.row === "day"
                width: ListView.view.width - Ui.px(8)  // room for the scroll bar
                height: Ui.px(day ? 54 : 32)
                Accessible.role: Accessible.ListItem
                Accessible.name: [row.title, row.text, row.count].filter(t => t).join(", ")
                RowGround {
                    cursor: item.ListView.isCurrentItem
                    onClicked: page.place(item.index)
                    onDoubleClicked: page.app.enter()
                }
                AppText {
                    id: title
                    visible: item.day
                    anchors.left: parent.left
                    anchors.leftMargin: Ui.px(12)
                    anchors.verticalCenter: parent.verticalCenter
                    width: Ui.px(Ui.narrow ? 76 : 130)
                    text: item.row.title
                    font.bold: true
                }
                KindMark {
                    id: mark
                    visible: !item.day
                    anchors.left: parent.left
                    anchors.leftMargin: Ui.px(Ui.narrow ? 88 : 142) - Ui.px(20)
                    anchors.verticalCenter: parent.verticalCenter
                    kind: item.row.kind || ""
                }
                AppText {
                    anchors.left: parent.left
                    anchors.leftMargin: Ui.px(Ui.narrow ? 88 : 142)
                    anchors.right: count.left
                    anchors.rightMargin: Ui.px(14)
                    anchors.verticalCenter: parent.verticalCenter
                    text: item.row.text
                    muted: item.day
                }
                AppText {
                    id: count
                    anchors.right: parent.right
                    anchors.rightMargin: Ui.px(12)
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.min(implicitWidth, item.width * .35)
                    text: item.row.count
                    muted: true
                    small: true
                }
            }
            footer: Item {
                width: list.width
                height: more.height + Ui.px(28)
                AppButton {
                    id: more
                    visible: list.count > 0
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: Ui.px(8)
                    text: backend.trailFar ? qsTr("Only the next days") : qsTr("See the week")
                    key: "M"
                    onClicked: backend.trailFar = !backend.trailFar
                }
            }
        }
        AppText { visible: list.count === 0; Layout.fillWidth: true; Layout.bottomMargin: Ui.margin; text: qsTr("This plan has no topics yet."); muted: true }

        ColumnLayout {
            visible: list.count > 0
            Layout.fillWidth: true
            Layout.topMargin: Ui.px(14)
            Layout.bottomMargin: Ui.px(20)
            spacing: Ui.px(8)
            RowLayout {
                Layout.fillWidth: true
                AppText { text: backend.cycle.title || ""; font.bold: true }
                AppText { Layout.fillWidth: true; text: ruler.hoveredText || backend.cycle.because || ""; muted: true; small: true }
                AppText { text: backend.cycle.count || ""; muted: true; small: true }
            }
            CycleRuler { id: ruler; Layout.fillWidth: true; segments: backend.cycle.segments || []; selected: page.turn ? page.turn.turn : 0 }
        }
    }
}
