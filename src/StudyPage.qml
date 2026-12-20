import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// The guided review: remember first, then look.
Item {
    id: page
    property var app
    property int task: 0
    readonly property var it: notebook.step
    readonly property bool card: it.kind === "card"
    readonly property bool mistake: it.kind === "mistake"

    function enter() {
        if (it.over)
            finish()
        else if (it.kind === "summary")
            notebook.next()
        else if (!it.shown)
            notebook.reveal()
    }
    function rate(value) {
        if (it.shown && (card || mistake && (value === 1 || value === 3)))
            notebook.answer(value)
    }
    function finish() {
        backend.refresh()
        app.leave("study")
        if (task)
            app.logStudy(task)
    }
    function move(by) { scroll.contentY = Math.max(0, Math.min(Math.max(0, scroll.contentHeight - scroll.height), scroll.contentY + by * Ui.px(60))) }
    onItChanged: scroll.contentY = 0

    ColumnLayout {
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.topMargin: Ui.margin
        anchors.bottomMargin: Ui.px(16)
        width: Math.min(parent.width - 2 * Ui.margin, Ui.px(680))
        spacing: Ui.px(14)
        RowLayout {
            Layout.fillWidth: true
            ColumnLayout {
                Layout.fillWidth: true
                spacing: Ui.px(3)
                AppText { Layout.fillWidth: true; text: page.it.over ? qsTr("That is all for this one") : page.it.title || ""; font.pixelSize: Ui.title; font.bold: true }
                AppText { Layout.fillWidth: true; text: page.it.over ? "" : page.it.topic || ""; muted: true }
            }
            AppText { visible: !page.it.over; text: page.it.count || ""; muted: true }
        }
        Flickable {
            id: scroll
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentHeight: column.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            clip: true
            ScrollBar.vertical: ScrollMark {}
            ColumnLayout {
                id: column
                width: scroll.width - Ui.px(12)
                spacing: Ui.px(16)
                AppText { Layout.fillWidth: true; visible: !page.it.over; text: page.it.front || ""; wrapMode: Text.Wrap; font.pixelSize: Math.round(Ui.base * (page.card ? 1.5 : 1.15)) }
                ColumnLayout {
                    visible: (page.it.shown || false) && page.it.kind !== "summary" && !page.it.over
                    Layout.fillWidth: true
                    spacing: Ui.px(8)
                    Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: roles.border }
                    AppText { Layout.fillWidth: true; visible: text !== ""; text: page.mistake ? (page.it.back ? qsTr("Right: %1").arg(page.it.back) : qsTr("You didn't note the right answer.")) : page.it.back || ""; wrapMode: Text.Wrap; font.pixelSize: Math.round(Ui.base * 1.25) }
                    AppText { Layout.fillWidth: true; visible: (page.it.chosen || "") !== ""; text: qsTr("You marked: %1").arg(page.it.chosen || ""); muted: true; wrapMode: Text.Wrap }
                    AppText { Layout.fillWidth: true; visible: (page.it.reasoning || "") !== ""; text: qsTr("Your reasoning: %1").arg(page.it.reasoning || ""); muted: true; wrapMode: Text.Wrap }
                    AppButton { visible: (page.it.link || "") !== ""; bare: true; text: qsTr("Open the link"); onClicked: Qt.openUrlExternally(page.it.link) }
                }
                AppText { visible: (page.it.made || false) && !page.it.over; text: qsTr("made by Claude, not verified"); color: roles.warning; small: true }
                AppText { visible: page.it.over || false; Layout.fillWidth: true; text: page.task ? qsTr("Now some new questions in your question bank, if there is time. Then log the review.") : qsTr("Cards and questions come back on their own days."); muted: true; wrapMode: Text.Wrap }
            }
        }
        Flow {
            Layout.fillWidth: true
            spacing: Ui.px(10)
            AppButton { objectName: "studyMain"; visible: !page.it.over && page.it.kind !== "summary" && !page.it.shown; primary: true; text: qsTr("Show the answer"); key: "Enter"; onClicked: page.enter() }
            Repeater {
                model: !page.it.over && page.it.shown ? page.card ? [[1, qsTr("Forgot")], [2, qsTr("Hard")], [3, qsTr("Good")], [4, qsTr("Easy")]] : page.mistake ? [[1, qsTr("Wrong again")], [3, qsTr("Got it")]] : [] : []
                delegate: AppButton { required property var modelData; text: modelData[1]; key: String(modelData[0]); onClicked: page.rate(modelData[0]) }
            }
            AppButton { visible: !page.it.over && page.it.kind === "summary"; primary: true; text: qsTr("Read"); key: "Enter"; onClicked: page.enter() }
            AppButton { visible: page.it.over || false; primary: true; text: page.task ? qsTr("Log") : qsTr("Done"); key: "Enter"; onClicked: page.finish() }
            AppButton { visible: library.current !== undefined && page.it.kind !== undefined && library.has(page.it.topicId || 0); bare: true; text: qsTr("Study material"); key: "M"; onClicked: page.app.openMaterial(page.it.topicId) }
            AppText { visible: backend.timer.active; height: Ui.px(30); verticalAlignment: Text.AlignVCenter; text: Ui.clock(backend.timer.shownSecs); muted: true }
        }
    }
}
