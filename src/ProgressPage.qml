import QtQuick
import QtQuick.Controls.Basic

Item {
    id: page
    property var app
    property string day: backend.today.date || ""
    readonly property var cells: backend.progress.cells || []
    readonly property int weeks: Ui.wide ? 52 : Ui.narrow ? 13 : 26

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
        contentHeight: column.implicitHeight + Ui.margin
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        ScrollBar.vertical: ScrollMark {}

        Column {
            id: column
            width: scroll.width - Ui.px(10)
            spacing: Ui.px(26)

            Flow {
                width: parent.width
                spacing: Ui.px(40)
                AppText { text: qsTr("Activity"); font.pixelSize: Ui.title; font.bold: true; width: Math.max(implicitWidth, Ui.wide ? column.width - Ui.px(560) : implicitWidth) }
                Repeater {
                    model: [{ value: backend.progress.hours, name: qsTr("of focus") }, { value: backend.progress.questions, name: qsTr("questions") },
                            { value: backend.progress.streak, name: qsTr("current streak") }, { value: backend.progress.best, name: qsTr("longest streak") }]
                    delegate: Column {
                        required property var modelData
                        spacing: Ui.px(3)
                        AppText { text: parent.modelData.value || ""; font.pixelSize: Ui.title }
                        AppText { text: parent.modelData.name; muted: true; small: true }
                    }
                }
            }

            Column {
                width: parent.width
                spacing: Ui.px(8)
                Item {
                    id: map
                    readonly property real step: width / page.weeks
                    readonly property real box: Math.min(step - Ui.px(4), Ui.px(26))
                    width: parent.width
                    height: Ui.px(20) + 7 * (box + Ui.px(4))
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
                            color: modelData.level < 0 ? "transparent" : roles.heat[modelData.level]
                            border.width: picked ? 2 : modelData.level < 0 ? 1 : 0
                            border.color: picked ? roles.text : roles.border
                            TapHandler { enabled: cell.modelData.level >= 0; onTapped: page.day = cell.modelData.date }
                        }
                    }
                }
                AppText {
                    width: parent.width
                    text: {
                        backend.progress // asks again when the numbers change
                        return backend.progress.empty ? qsTr("The chart starts on your first day of study.") : page.day ? backend.activityOn(page.day).text : ""
                    }
                    muted: true
                    small: true
                    wrapMode: Text.Wrap
                }
            }

            Column {
                visible: (backend.progress.subjects || []).length > 0
                width: Math.min(parent.width, Ui.px(620))
                spacing: Ui.px(12)
                AppText { text: qsTr("Time by subject, last 30 days"); font.bold: true }
                Repeater {
                    model: backend.progress.subjects || []
                    delegate: Item {
                        id: bar
                        required property var modelData
                        width: parent.width
                        height: name.implicitHeight
                        AppText { id: name; width: parent.width * .4 - Ui.px(10); text: bar.modelData.name }
                        Rectangle {
                            anchors.left: parent.left
                            anchors.leftMargin: parent.width * .4
                            anchors.verticalCenter: parent.verticalCenter
                            width: parent.width * .45
                            height: Ui.px(7)
                            color: roles.track
                            Rectangle { width: parent.width * bar.modelData.share; height: parent.height; color: roles.accent }
                        }
                        AppText { anchors.right: parent.right; text: bar.modelData.time; muted: true }
                    }
                }
            }
        }
    }
}
