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
        else if (row && row.kind === "review" && (row.reviews || []).length)
            app.openTrailReviews(row)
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
        anchors.fill: parent
        anchors.margins: Ui.margin
        anchors.bottomMargin: 0
        spacing: Ui.px(18)

        PageHead {
            eyebrow: qsTr("Schedule")
            title: qsTr("Coming days")
            subtitle: backend.plan.hasExam ? [backend.plan.examTitle, backend.plan.examFit].filter(t => t).join(". ") : qsTr("What comes after today. It adjusts itself to what you study.")
            AppButton { visible: list.count > 0; glyph: G.calendar; text: backend.trailFar ? qsTr("Only the next days") : qsTr("See the week"); key: "M"; onClicked: backend.trailFar = !backend.trailFar }
        }
        Card {
            visible: list.count > 0
            padding: Ui.px(20)
            spacing: Ui.px(12)
            RowLayout {
                Layout.fillWidth: true
                spacing: Ui.px(6)
                AppText { text: backend.cycle.title || ""; font.weight: Font.DemiBold; font.pixelSize: Ui.base + 1 }
                HelpTip {
                    title: qsTr("The study cycle")
                    body: qsTr("Each piece of the bar is one subject's turn in this round, as long as its focuses. Lit pieces are done, the tinted ones are today's, a struck one was skipped. Point at a piece to see its subject.")
                }
                Item { Layout.fillWidth: true }
                AppText { text: ruler.hoveredText || backend.cycle.count || ""; muted: true; small: true }
            }
            CycleRuler { id: ruler; Layout.fillWidth: true; segments: backend.cycle.segments || []; selected: page.turn ? page.turn.turn : 0 }
        }
        Card {
            visible: list.count === 0
            RowLayout {
                spacing: Ui.px(12)
                Icon { glyph: G.info; size: Ui.heading; color: roles.textMuted }
                AppText { Layout.fillWidth: true; text: qsTr("This plan has no topics yet."); muted: true }
            }
        }
        Rectangle {
            visible: list.count > 0
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.bottomMargin: Ui.px(18)
            radius: Ui.radius
            color: Ui.raised
            border.width: 1
            border.color: Ui.line
        ListView {
            id: list
            objectName: "trailList"
            anchors.fill: parent
            anchors.margins: Ui.px(8)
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
                width: ListView.view.width
                height: day ? subjects.implicitHeight + Ui.px(30) : Ui.px(32)
                Accessible.role: Accessible.ListItem
                Accessible.name: [row.title, row.text, row.count].filter(t => t).join(", ")
                RowGround {
                    lined: item.day && !item.row.open
                    cursor: item.ListView.isCurrentItem
                    onClicked: page.place(item.index)
                    onDoubleClicked: page.app.enter()
                }
                AppText {
                    id: title
                    visible: item.day
                    anchors.left: parent.left
                    anchors.leftMargin: Ui.inset
                    anchors.top: subjects.top
                    width: Ui.px(Ui.narrow ? 76 : 118)
                    text: item.row.title
                    font.weight: Font.DemiBold
                }
                Icon {
                    visible: item.day
                    anchors.right: parent.right
                    anchors.rightMargin: Ui.px(8)
                    anchors.verticalCenter: title.verticalCenter
                    glyph: G.chevronRight
                    size: Ui.base
                    color: roles.textMuted
                    rotation: item.row.open ? 90 : 0
                    Behavior on rotation { NumberAnimation { duration: Ui.fast; easing.type: Easing.OutCubic } }
                    // The arrow opens or closes the day too, with room around it for the pointer.
                    MouseArea {
                        anchors.centerIn: parent
                        width: Ui.px(36)
                        height: Ui.px(36)
                        cursorShape: Qt.PointingHandCursor
                        onClicked: { page.place(item.index); backend.openTrailDay(item.row.open ? "" : item.row.date) }
                    }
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
                    id: subjects
                    anchors.left: parent.left
                    anchors.leftMargin: Ui.px(Ui.narrow ? 88 : 142)
                    anchors.right: count.left
                    anchors.rightMargin: Ui.px(14)
                    anchors.verticalCenter: parent.verticalCenter
                    text: item.row.text
                    wrapMode: item.day ? Text.Wrap : Text.NoWrap
                    lineHeight: 1.25
                }
                AppText {
                    id: count
                    anchors.right: parent.right
                    anchors.rightMargin: item.day ? Ui.px(30) : Ui.inset
                    anchors.top: subjects.top
                    width: Math.min(implicitWidth, item.width * .35)
                    text: item.row.count
                    muted: true
                    small: true
                }
            }
        }
    }
    }
}
