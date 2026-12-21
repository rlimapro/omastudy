import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Item {
    id: page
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
            spacing: Ui.px(34)

            PageHead {
                title: qsTr("Progress")
                AppButton { text: qsTr("Log a mock exam"); key: "S"; onClicked: page.app.openMock(0) }
                AppButton { text: qsTr("Essays"); key: "D"; onClicked: page.app.openEssays(0) }
            }

            // The days on one side, what they add up to on the other.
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
                            AppText { text: figure.modelData.value || ""; font.pixelSize: Math.round(Ui.unit * 1.9) }
                            AppText { text: figure.modelData.name; muted: true; small: true }
                        }
                    }
                }
            }

            GridLayout {
                Layout.fillWidth: true
                columns: Ui.wide ? 2 : 1
                columnSpacing: Ui.px(48)
                rowSpacing: Ui.px(34)
                uniformCellWidths: Ui.wide

                ColumnLayout {
                    visible: (backend.progress.right || []).length > 0
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignTop
                    spacing: Ui.px(14)
                    SectionHead { title: qsTr("Right answers by subject") }
                    Repeater {
                        model: backend.progress.right || []
                        delegate: Meter { required property var modelData; name: modelData.name; detail: modelData.text; share: modelData.share; drawn: modelData.enough; ink: roles.kindQuestions }
                    }
                }
                ColumnLayout {
                    visible: (backend.progress.subjects || []).length > 0
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignTop
                    spacing: Ui.px(14)
                    SectionHead { title: qsTr("Time by subject"); detail: qsTr("last 30 days") }
                    Repeater {
                        model: backend.progress.subjects || []
                        delegate: Meter { required property var modelData; name: modelData.name; detail: modelData.time; share: modelData.share }
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignTop
                    spacing: Ui.px(12)
                    SectionHead { title: qsTr("Mock exams") }
                    AppText { Layout.fillWidth: true; visible: text !== ""; text: backend.progress.mockText || ""; muted: true; wrapMode: Text.Wrap }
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
                                AppButton { bare: true; text: qsTr("Delete"); onClicked: backend.removeMock(exam.modelData.mock) }
                            }
                        }
                    }
                }
                ColumnLayout {
                    visible: (backend.progress.weak || []).length > 0
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignTop
                    spacing: Ui.px(4)
                    SectionHead { title: qsTr("Topics to strengthen"); Layout.bottomMargin: Ui.px(8) }
                    Repeater {
                        model: backend.progress.weak || []
                        delegate: Item {
                            id: weak
                            required property var modelData
                            Layout.fillWidth: true
                            Layout.leftMargin: -Ui.inset
                            Layout.rightMargin: -Ui.inset
                            implicitHeight: Ui.px(44)
                            RowGround { onClicked: page.app.openTopic(weak.modelData.topic) }
                            Column {
                                anchors.left: parent.left
                                anchors.leftMargin: Ui.inset
                                anchors.right: mastery.left
                                anchors.rightMargin: Ui.px(12)
                                anchors.verticalCenter: parent.verticalCenter
                                AppText { width: parent.width; text: weak.modelData.name }
                                AppText { width: parent.width; text: weak.modelData.subject; muted: true; small: true }
                            }
                            AppText { id: mastery; anchors.right: parent.right; anchors.rightMargin: Ui.inset; anchors.verticalCenter: parent.verticalCenter; text: weak.modelData.mastery; muted: true; small: true }
                        }
                    }
                }
            }
            Item { implicitHeight: Ui.px(10) }
        }
    }
}
